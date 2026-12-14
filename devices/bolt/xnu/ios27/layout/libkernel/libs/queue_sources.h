// Two additional serial queues share the existing XNU pthread pool. Only
// the owner creates and drains them. Workers run outside the scheduler lock.
#define MQ_API __attribute__((used,noinline))
static bool mq_serial(dispatch_queue_t q) {
    return (q==&lanes[2] || q==&lanes[3]) && q->width==1;
}
MQ_API dispatch_queue_t dispatch_queue_create(const char *label,const void *attr) {
    if(attr) return NULL;
    unsigned n=0;
    if(label) while(label[n]) if(++n>=sizeof(lanes[0].label)) return NULL;
    lock();
    dispatch_queue_t q=NULL;
    for(unsigned i=2;i<lane_count;i++) if(!lanes[i].width) {
        q=lanes+i;
        q->base=(struct dispatch_object_s){D_QUEUE,1};
        for(unsigned j=0;j<n;j++) q->label[j]=label[j];
        q->label[n]=0;
        q->width=1;
        break;
    }
    unlock();
    return q;
}
MQ_API const char *dispatch_queue_get_label(dispatch_queue_t q) {
    CHECK(mq_serial(q));
    return q->label;
}
MQ_API void dispatch_suspend(dispatch_queue_t q) {
    lock();
    CHECK(mq_serial(q) && q->suspended!=UINT32_MAX);
    q->suspended++;
    unlock();
}
MQ_API void dispatch_resume(dispatch_queue_t q) {
    lock();
    CHECK(mq_serial(q) && q->suspended);
    if(!--q->suspended) CHECK(!pthread_cond_broadcast(&changed));
    unlock();
}
static void mq_drain(dispatch_queue_t q) {
    lock();
    CHECK(mq_serial(q) && !q->suspended && pthread_self()==initial);
    while(q->active || q->items_head) wait_for(&changed);
    CHECK(!q->items_tail);
    unlock();
}

// Private type descriptors. Only identity is consumed by the project.
typedef struct { short filter; } MQType;
const MQType _dispatch_source_type_mach_recv={EVFILT_MACHPORT};
const MQType _dispatch_source_type_timer={EVFILT_TIMER};
enum { mq_source_kind=4 };
typedef struct {
    struct dispatch_object_s base;
    dispatch_queue_t queue;
    EventLoop loop;
    const MQType *type;
    uintptr_t handle;
    void *context;
    dispatch_function_t event,cancel;
    dispatch_block_t event_block,cancel_block;
    bool active,registered,canceled,finished,timer_set;
} *MQSource;

MQ_API void dispatch_retain(void *object) {
    struct dispatch_object_s *o=object;
    lock();
    CHECK(o && o->refs && o->refs!=UINT32_MAX && (o->kind==mq_source_kind || o->kind==D_QUEUE));
    o->refs++;
    unlock();
}
MQ_API void dispatch_release(void *object) {
    struct dispatch_object_s *o=object;
    lock();
    CHECK(o && o->refs);
    if(!--o->refs) {
        if(o->kind==D_QUEUE) {
            dispatch_queue_t q=object;
            CHECK(mq_serial(q) && !q->suspended && !q->active && !q->items_head && !q->items_tail);
            q->context=NULL;
            q->width=0;
        } else {
            MQSource s=object;
            CHECK(o->kind==mq_source_kind && s->finished);
            dispatch_queue_t target=s->queue;
            unlock();
            mfm_free(s);
            dispatch_release(target);
            return;
        }
    }
    unlock();
}
MQ_API void dispatch_set_context(void *object,void *ctx) {
    struct dispatch_object_s *o=object;
    if(o->kind==D_QUEUE) ((dispatch_queue_t)object)->context=ctx;
    else {
        MQSource s=object;
        CHECK(o->kind==mq_source_kind && !s->active);
        s->context=ctx;
    }
}
MQ_API void *dispatch_get_context(void *object) {
    struct dispatch_object_s *o=object;
    CHECK(o->kind==D_QUEUE || o->kind==mq_source_kind);
    return o->kind==D_QUEUE?((dispatch_queue_t)object)->context:((MQSource)object)->context;
}

MQ_API MQSource dispatch_source_create(const MQType *type,uintptr_t handle,
                                       unsigned long mask,dispatch_queue_t q) {
    if(mask || !mq_serial(q)) return NULL;
    if(type==&_dispatch_source_type_mach_recv) {
        if(!handle || handle>=UINT32_MAX) return NULL;
    } else if(type!=&_dispatch_source_type_timer || handle) return NULL;
    MQSource s=_dispatch_object_alloc(mq_source_kind,sizeof(*s));
    s->loop.fd=syscall6(loop_kqueue,0,0,0,0,0,0);
    CHECK(s->loop.fd>=0);
    s->type=type;
    s->handle=handle;
    s->queue=q;
    dispatch_retain(q);
    return s;
}
MQ_API uintptr_t dispatch_source_get_handle(MQSource s) { return s->handle; }
MQ_API void dispatch_source_set_event_handler_f(MQSource s,dispatch_function_t f) {
    CHECK(!s->active && !s->event_block && f);
    s->event=f;
}
MQ_API void dispatch_source_set_event_handler(MQSource s,dispatch_block_t work) {
    CHECK(!s->active && !s->event && !s->event_block && work);
    s->event_block=Block_copy(work);
}
MQ_API void dispatch_source_set_mandatory_cancel_handler_f(MQSource s,dispatch_function_t f) {
    CHECK(!s->active && !s->cancel_block && f);
    s->cancel=f;
}
MQ_API void dispatch_source_set_mandatory_cancel_handler(MQSource s,dispatch_block_t work) {
    CHECK(!s->active && !s->cancel && !s->cancel_block && work);
    s->cancel_block=Block_copy(work);
}
MQ_API void dispatch_source_set_timer(MQSource s,dispatch_time_t start,uint64_t interval,uint64_t leeway) {
    CHECK(!s->active && s->type==&_dispatch_source_type_timer && start==DISPATCH_TIME_NOW &&
          interval==DISPATCH_TIME_FOREVER && !leeway);
    s->timer_set=true;
}
MQ_API void dispatch_activate(MQSource s) {
    CHECK(!s->active && (s->event || s->event_block) && (s->cancel || s->cancel_block));
    if(s->type==&_dispatch_source_type_timer) {
        CHECK(s->timer_set);
        // Round an immediate one-shot deadline to one guest millisecond.
        loop_change(&s->loop,1,EVFILT_TIMER,EV_ADD|EV_ONESHOT,0,1);
    } else loop_change(&s->loop,s->handle,EVFILT_MACHPORT,EV_ADD|EV_DISPATCH,0,0);
    s->active=s->registered=true;
}
// Only the owner pumps the kqueue. The serial lane orders cancellation
// after a running handler. Disable before enqueue, rearm only after return.
static void mq_poll(MQSource s) {
    CHECK(pthread_self()==initial && s->active && !s->canceled);
    struct kevent e=loop_wait(&s->loop);
    CHECK(e.filter==s->type->filter);
    if(e.filter==EVFILT_TIMER) {
        CHECK(e.ident==1 && e.data>0);
        s->registered=false;
    } else CHECK(e.ident==s->handle && e.data==s->handle);
    dispatch_async(s->queue,^{
        lock();
        bool deliver=!s->canceled;
        unlock();
        if(deliver) {
            if(s->event) s->event(s->context);
            else s->event_block();
        }
        lock();
        if(s->registered) loop_change(&s->loop,s->handle,EVFILT_MACHPORT,EV_ENABLE,0,0);
        unlock();
    });
}
MQ_API void dispatch_source_cancel(MQSource s) {
    lock();
    CHECK(s->active);
    if(s->canceled) { unlock(); return; }
    s->canceled=true;
    if(s->registered) {
        loop_change(&s->loop,s->handle?s->handle:1,s->type->filter,EV_DELETE,0,0);
        s->registered=false;
    }
    unlock();
    dispatch_retain(s);
    dispatch_async(s->queue,^{
        loop_empty(&s->loop);
        CHECK(!syscall6(SYS_close,s->loop.fd,0,0,0,0,0));
        if(s->cancel) s->cancel(s->context);
        else s->cancel_block();
        if(s->event_block) Block_release(s->event_block);
        if(s->cancel_block) Block_release(s->cancel_block);
        s->finished=true;
        dispatch_release(s);
    });
}
#undef MQ_API
