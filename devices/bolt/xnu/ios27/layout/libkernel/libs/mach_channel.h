// Project implementation of the libdispatch-1415 Mach SPI subset. One
// serialized owner, copied simple messages, bounded asynchronous waiters.
#define DM_API __attribute__((noinline,used))
typedef unsigned long DMReason;
enum { dm_connected=1,dm_received,dm_sent,dm_failed,dm_unsent,dm_barrier,
       dm_disconnected,dm_canceled,dm_reply,dm_deferred,dm_term,dm_lost };
typedef struct {
    Packet packet;
    size_t size;
    void *context;
    unsigned refs;
} *DMMessage;
typedef void (*DMHandler)(void *,DMReason,DMMessage,int);
typedef struct {
    unsigned long version;
    bool (*direct)(void *,DMReason,DMMessage,int);
    dispatch_queue_t (*queue)(void *);
    void (*reply)(void *,DMReason,DMMessage);
    bool (*sigterm)(void *);
} DMHooks;
#ifdef LAB_QUEUES
enum { dm_capacity=4 };
#else
enum { dm_capacity=1 };
#endif
typedef struct {
    Port port;
    void *context;
    dispatch_queue_t queue;
} DMWaiter;
typedef struct {
    EventLoop events;
    dispatch_queue_t queue;
    DMHandler handler;
    void *context;
    Port send,checkin_port;
    DMWaiter waiters[dm_capacity];
    unsigned workers;
    DMMessage checkin;
    unsigned fences,pending,queued;
    bool active,canceled;
} *DMChannel;
static const DMHooks *dm_hooks;
static unsigned dm_live;
static Port dm_handoff_port;

DM_API DMMessage dispatch_mach_msg_create(Header *h,size_t n,unsigned destructor,Header **out) {
    if(destructor || n<sizeof(Header) || n>sizeof(Packet)) return NULL;
    DMMessage m=mfm_alloc(sizeof(*m));
    CHECK(m);
    *m=(__typeof__(*m)){.size=n,.refs=1};
    if(h) dict_copy(&m->packet,h,n);
    if(out) *out=&m->packet.buf.h;
    dm_live++;
    return m;
}
DM_API Header *dispatch_mach_msg_get_msg(DMMessage m,size_t *n) {
    CHECK(m && m->refs);
    if(n) *n=m->size;
    return &m->packet.buf.h;
}
static void dm_release(DMMessage m) {
    CHECK(m && m->refs && dm_live);
    if(!--m->refs) { dm_live--; mfm_free(m); }
}
static DMMessage dm_right(Port send,Port receive) {
    Header h={0,sizeof(Header),send,receive,0,0};
    return dispatch_mach_msg_create(&h,sizeof(h),0,NULL);
}
DM_API void dispatch_mach_hooks_install_4libxpc(const DMHooks *hooks) {
    CHECK(!dm_hooks && hooks && hooks->version==3 && hooks->direct &&
          hooks->queue && hooks->reply && hooks->sigterm);
    dm_hooks=hooks;
}
DM_API DMChannel dispatch_mach_create_4libxpc(const char *label,dispatch_queue_t q,
                                             void *ctx,DMHandler handler) {
    (void)label;
    CHECK(dm_hooks && handler && q==&main_lane && pthread_self()==initial);
    DMChannel c=mfm_alloc(sizeof(*c));
    CHECK(c);
    *c=(__typeof__(*c)){.queue=q,.context=ctx,.handler=handler};
    c->events.fd=syscall6(loop_kqueue,0,0,0,0,0,0);
    CHECK(c->events.fd>=0);
    return c;
}
// Each notification consumes a message reference. A direct hook may take
// the event inline. Otherwise publish it to the main queue.
static void dm_notify(DMChannel c,DMReason reason,DMMessage m,int error) {
    if(m && reason!=dm_received && dm_hooks->direct(c->context,reason,m,error)) {
        dm_release(m);
        return;
    }
    c->pending++;
    dispatch_async(c->queue,^{
        CHECK(main_running && !dm_handoff_port);
        if(reason==dm_received) dm_handoff_port=m->packet.buf.h.remote;
        c->handler(c->context,reason,m,error);
        dm_handoff_port=0;
        if(m) dm_release(m);
        c->pending--;
    });
}
static void dm_destination(DMChannel c,Port send,DMMessage checkin) {
    CHECK(!c->checkin);
    c->send=send;
    c->checkin=checkin;
    c->checkin_port=0;
    if(checkin) {
        CHECK(send && checkin->refs);
        checkin->refs++;
        c->checkin_port=checkin->packet.buf.h.remote;
    }
}
DM_API void dispatch_mach_connect(DMChannel c,Port receive,Port send,DMMessage checkin) {
    CHECK(!c->active && !c->canceled && !dm_hooks->sigterm(c->context));
    c->active=true;
    c->events.inbox=receive;
    if(receive) loop_change(&c->events,receive,EVFILT_MACHPORT,EV_ADD,0,0);
    dm_destination(c,send,checkin);
    dm_notify(c,dm_connected,NULL,0);
}
DM_API Port dispatch_mach_get_checkin_port(DMChannel c) {
    return c->canceled?UINT32_MAX:c->checkin_port;
}
static DMWaiter *dm_find(DMChannel c,Port p) {
    for(unsigned i=0;i<dm_capacity;i++) if(c->waiters[i].port==p) return c->waiters+i;
    return NULL;
}
static void dm_complete(DMChannel c,DMReason reason,DMMessage m) {
    Port p=m->packet.buf.h.local;
    DMWaiter *w=dm_find(c,p);
    CHECK(p && w);
    loop_change(&c->events,p,EVFILT_MACHPORT,EV_DELETE,0,0);
    m->context=w->context;
    dispatch_queue_t q=w->queue;
    *w=(DMWaiter){0};
    if(!q) {
        dm_notify(c,reason==dm_lost?dm_disconnected:dm_received,m,0);
        return;
    }
#ifdef LAB_QUEUES
    if(q!=&main_lane) {
        // Keep ownership changes on the original lane. The worker borrows
        // the message until the hook returns. Cancellation must wait for it.
        c->workers++;
        dispatch_async(q,^{
            dm_hooks->reply(c->context,reason,m);
            dispatch_async(c->queue,^{
                dm_release(m);
                CHECK(c->workers);
                if(!--c->workers && c->canceled) dm_notify(c,dm_canceled,NULL,0);
            });
        });
        return;
    }
#endif
    c->pending++;
    dispatch_async(q,^{
        dm_hooks->reply(c->context,reason,m);
        dm_release(m);
        c->pending--;
    });
}
static void dm_disconnect(DMChannel c) {
    CHECK(!c->fences && !c->queued);
    for(unsigned i=0;i<dm_capacity;i++) {
        Port p=c->waiters[i].port;
        if(p) dm_complete(c,dm_lost,dm_right(0,p));
    }
    if(c->checkin) {
        DMMessage m=c->checkin;
        c->checkin=NULL;
        dm_notify(c,dm_unsent,m,0);
    }
    if(c->send) dm_notify(c,dm_disconnected,dm_right(c->send,0),0);
    c->send=0;
}
DM_API void dispatch_mach_reconnect(DMChannel c,Port send,DMMessage checkin) {
    CHECK(c->active && !c->canceled);
    dm_disconnect(c);
    dm_destination(c,send,checkin);
}
DM_API void dispatch_mach_cancel(DMChannel c) {
    if(c->canceled) return;
    CHECK(c->active);
    c->canceled=true;
    dm_disconnect(c);
    Port p=c->events.inbox;
    if(p) {
        loop_change(&c->events,p,EVFILT_MACHPORT,EV_DELETE,0,0);
        c->events.inbox=0;
        dm_notify(c,dm_disconnected,dm_right(0,p),0);
    }
    if(!c->workers) dm_notify(c,dm_canceled,NULL,0);
}
static void dm_destroy(DMChannel c) {
    CHECK(c->canceled && !c->pending && !c->queued && !c->fences && !c->workers && !c->checkin);
    for(unsigned i=0;i<dm_capacity;i++) CHECK(!c->waiters[i].port);
    loop_empty(&c->events);
    CHECK(!syscall6(SYS_close,c->events.fd,0,0,0,0,0));
    mfm_free(c);
}
static int dm_send(DMMessage m,Port port) {
    Header *h=&m->packet.buf.h;
    CHECK(h->size==m->size && !(h->bits&COMPLEX) && !h->voucher);
    if((h->bits&31)!=ONCE) {
        CHECK((h->bits&31)==COPY_SEND && port);
        h->remote=port;
    }
    return message(&m->packet.buf,SEND|QUEUE_CALL,0);
}
static void dm_send_now(DMChannel c,DMMessage m,DMReason *result,int *error) {
    *error=0;
    if(c->checkin) {
        DMMessage first=c->checkin;
        c->checkin=NULL;
        int err=dm_send(first,c->checkin_port);
        dm_notify(c,err?dm_failed:dm_sent,first,err);
        if(err) { *result=dm_unsent; return; }
    }
    *error=dm_send(m,c->send);
    *result=*error?dm_failed:dm_sent;
}
// A queued submission owns a message reference until its disposition
// has reached the direct hook or the queued handler. The caller registers
// the request’s reply port before this lane can drain the queued submission.
static void dm_submit(DMChannel c,DMMessage m,unsigned opts,unsigned long flags,
                      DMReason *result,int *error,bool async_reply) {
    CHECK(c->active && !opts && !flags && result && error);
    *error=0;
    if(c->canceled) { *result=dm_unsent; return; }
    if(c->fences || c->queued) {
        Port reply=m->packet.buf.h.local;
        m->refs++;
        c->queued++;
        *result=dm_deferred;
        dispatch_async(c->queue,^{
            DMReason status;
            int err;
            dm_send_now(c,m,&status,&err);
            c->queued--;
            if(async_reply && status!=dm_sent) dm_complete(c,dm_lost,dm_right(0,reply));
            dm_notify(c,status,m,err);
        });
        return;
    }
    dm_send_now(c,m,result,error);
}
DM_API void dispatch_mach_send_with_result(DMChannel c,DMMessage m,unsigned opts,
                                          unsigned long flags,DMReason *result,int *error) {
    dm_submit(c,m,opts,flags,result,error,false);
}
static DMMessage dm_receive(Port p) {
    Buffer b;
    CHECK(!message(&b,0,p) && b.h.local==p && !b.h.voucher && !(b.h.bits&COMPLEX));
    DMMessage m=dispatch_mach_msg_create(&b.h,b.h.size,0,NULL);
    CHECK(m);
    return m;
}
DM_API DMMessage dispatch_mach_send_with_result_and_wait_for_reply(DMChannel c,DMMessage m,
        unsigned opts,unsigned long flags,DMReason *result,int *error) {
    Header *h=&m->packet.buf.h;
    CHECK(!c->queued && !c->fences && !h->local && ((h->bits>>8)&31)==MAKE_ONCE);
    Port reply=allocate_port();
    CHECK(reply);
    h->local=reply;
    dispatch_mach_send_with_result(c,m,opts,flags,result,error);
    h->local=0;
    DMMessage answer=*result==dm_sent?dm_receive(reply):NULL;
    CHECK(!drop_receive(reply));
    return answer;
}
DM_API void dispatch_mach_send_with_result_and_async_reply_4libxpc(DMChannel c,DMMessage m,
        unsigned opts,unsigned long flags,DMReason *result,int *error) {
    Header *h=&m->packet.buf.h;
    Port port=h->local;
    CHECK(port && port!=c->events.inbox && ((h->bits>>8)&31)==MAKE_ONCE);
    DMWaiter *slot=dm_find(c,0);
    if(!slot || dm_find(c,port)) {
        *result=dm_unsent;
        *error=0;
        return;
    }
    dispatch_queue_t q=dm_hooks->queue(m->context);
#ifdef LAB_QUEUES
    CHECK(!q || q==&main_lane || mq_serial(q));
#else
    CHECK(!q || q==&main_lane);
#endif
    dm_submit(c,m,opts,flags,result,error,true);
    if(*result!=dm_sent && *result!=dm_deferred) return;
    *slot=(DMWaiter){port,m->context,q};
    loop_change(&c->events,port,EVFILT_MACHPORT,EV_ADD,0,0);
}
static void dm_poll(DMChannel c) {
    CHECK(c->active && !c->canceled);
    struct kevent e=loop_wait(&c->events);
    CHECK(e.filter==EVFILT_MACHPORT && e.ident && e.ident==e.data);
    Port p=e.ident;
    bool waiting=dm_find(c,p)!=NULL;
    CHECK(waiting || p==c->events.inbox);
    DMMessage m=dm_receive(p);
    if(waiting) dm_complete(c,m->packet.buf.h.id==rpc_abandoned?dm_lost:dm_received,m);
    else dm_notify(c,dm_received,m,0);
}

// The main queue serializes both directions. Synchronous round trips
// require a drained lane because they cannot pump their own send fence.
DM_API void dispatch_mach_send_barrier(DMChannel c,dispatch_block_t work) {
    CHECK(c->active && !c->canceled && work);
    c->fences++;
    dispatch_async(c->queue,^{
        work();
        c->handler(c->context,dm_barrier,NULL,0);
        c->fences--;
    });
}
DM_API void dispatch_mach_send_barrier_f(DMChannel c,void *ctx,dispatch_function_t f) {
    dispatch_mach_send_barrier(c,^{ f(ctx); });
}
DM_API void dispatch_mach_receive_barrier_f(DMChannel c,void *ctx,dispatch_function_t f) {
    CHECK(c->active && !c->canceled);
    c->pending++;
    dispatch_async(c->queue,^{
        f(ctx);
        c->handler(c->context,dm_barrier,NULL,0);
        c->pending--;
    });
}
DM_API void dispatch_mach_handoff_reply(dispatch_queue_t q,Port port,dispatch_block_t work) {
    CHECK(q==&main_lane && main_running && port && dm_handoff_port==port);
    dm_handoff_port=0;
    dispatch_async(q,^{
        CHECK(!dm_handoff_port);
        dm_handoff_port=port;
        work();
        dm_handoff_port=0;
    });
}
DM_API void dispatch_mach_handoff_reply_f(dispatch_queue_t q,Port p,void *ctx,dispatch_function_t f) {
    dispatch_mach_handoff_reply(q,p,^{ f(ctx); });
}
#undef DM_API
