// Owner-thread submissions to the service registered by this client's
// supervisor. The transport lane serializes request/reply and cancellation.
typedef xpc_object_t xpc_connection_t;
typedef void (^XVHandler)(xpc_object_t);
typedef struct {
    dispatch_queue_t queue;
    Port service;
    unsigned pid,serial,rejected;
#ifdef LAB_ENDPOINTS
    unsigned role,generation,manager,received;
    Port inbox,directory;
    LabThread *configurator;
#endif
#ifdef LAB_TRANSFER
    bool draining;
#endif
    bool active,canceled;
    XVHandler handler;
    void *context;
    dispatch_function_t finalizer;
} XVConnection;
static RpcClient *xv_registry;
static XVConnection *xv_state(xpc_connection_t x) {
    CHECK(x && x->kind==XV_CONN);
#ifdef LAB_ENDPOINTS
    CHECK(pthread_self()==initial || ((XVConnection *)x->connection)->configurator==pthread_self());
#else
    CHECK(pthread_self()==initial);
#endif
    return x->connection;
}
static void xv_close(xpc_object_t x) {
    XVConnection *c=x->connection;
    CHECK(c->canceled && !c->service && !c->handler);
    if(c->finalizer && c->context) c->finalizer(c->context);
#ifdef LAB_ENDPOINTS
    CHECK(!c->inbox && !c->directory);
#endif
    if(c->queue) dispatch_release(c->queue);
    mfm_free(c);
}
static xpc_connection_t xv_connection_new(dispatch_queue_t q) {
    xpc_connection_t x=xv_new(XV_CONN);
    XVConnection *c=mfm_alloc(sizeof(*c));
    CHECK(c);
    *c=(XVConnection){.queue=q};
    if(q) dispatch_retain(q);
    x->connection=c;
    return x;
}
XV_API xpc_connection_t xpc_connection_create_mach_service(const char *name,
        dispatch_queue_t q,uint64_t flags) {
    if(!xv_registry || !name || chars(name)!=sizeof(SCALE_NAME)-1 ||
       !equal_bytes(name,SCALE_NAME,sizeof(SCALE_NAME)) || flags || !mq_serial(q)) return NULL;
    return xv_connection_new(q);
}
#ifdef LAB_ENDPOINTS
#ifdef LAB_OBJECTS
#include "xpc_objects.h"
#endif
#include "xpc_endpoints.h"
#endif
XV_API void xpc_connection_set_event_handler(xpc_connection_t x,XVHandler handler) {
    XVConnection *c=xv_state(x);
    CHECK(handler && !c->handler && !c->active && !c->canceled);
    c->handler=Block_copy(handler);
}
XV_API void xpc_connection_set_context(xpc_connection_t x,void *ctx) {
    XVConnection *c=xv_state(x);
    CHECK(!c->active && !c->canceled);
    c->context=ctx;
}
XV_API void *xpc_connection_get_context(xpc_connection_t x) { return xv_state(x)->context; }
XV_API void xpc_connection_set_finalizer_f(xpc_connection_t x,dispatch_function_t fn) {
    XVConnection *c=xv_state(x);
    CHECK(!c->active && !c->canceled);
    c->finalizer=fn;
}
XV_API int xpc_connection_get_pid(xpc_connection_t x) {
    XVConnection *c=xv_state(x);
    return c->active && !c->canceled?c->pid:0;
}
XV_API void xpc_connection_activate(xpc_connection_t x) {
    XVConnection *c=xv_state(x);
    if(c->active || c->canceled) return;
#ifdef LAB_ENDPOINTS
    if(c->role) {
        CHECK(c->handler && c->queue);
        xe_activate(c);
        return;
    }
#endif
    CHECK(c->handler && xv_registry && xv_registry->service);
    c->service=xv_registry->service;
    CHECK(!trap8(MOD_REFS,self_task(),c->service,0,1,0,0,0,0));
    c->pid=xv_registry->provider;
    c->active=true;
}

// Each call owns a fresh reply port. No replies are multiplexed on the
// service directory's existing inbox.
static xpc_object_t xv_exchange(XVConnection *c,const XVWire *wire) {
    CHECK(pthread_self()!=initial && c->service);
    Dict fields;
    reset_dict(&fields);
    CHECK(put_data(&fields,"tree",wire->bytes,wire->len));
    Port reply=allocate_port();
    Packet p;
    unsigned serial=++c->serial;
    CHECK(reply && serial);
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,c->service,reply,0,xv_request},
                &fields,serial,0);
    uint32_t rc=message(&p.buf,SEND|QUEUE_CALL,reply);
    CHECK(!drop_receive(reply));
    if(rc) return NULL;
    Header h=p.buf.h;
#ifdef LAB_ENDPOINTS
    if(h.id==rpc_abandoned && h.size==sizeof(Header) && h.local==reply &&
       !h.remote && !h.voucher && !(h.bits&COMPLEX) && c->role==xe_named) {
        xe_interrupted(c);
#ifdef LAB_TRANSFER
        return XT_INTERRUPTED;
#else
        return NULL;
#endif
    }
#endif
    Envelope e;
    uint64_t pid;
    CHECK(h.id==RESPONSE_ID && h.local==reply && !h.remote && !h.voucher &&
          !(h.bits&COMPLEX) && decode_dict(&p,&e) && e.serial==serial &&
          get_number(&e.dict,"pid",&pid) && pid==c->pid && pid!=my_pid());
    if(is_bool(&e.dict,"ok",0)) {
        CHECK(e.dict.count==2);
        c->rejected++;
        return NULL;
    }
    Slice s;
    XVTree tree;
    CHECK(is_bool(&e.dict,"ok",1) && e.dict.count==3 &&
          get_field(&e.dict,"tree",DATA,&s) && xv_validate(&tree,s));
    return xv_unpack(&tree,s.data,0);
}
typedef struct { XVConnection *c; XVWire wire; xpc_object_t reply; } XVCall;
static void xv_sync_call(void *ctx) {
    XVCall *call=ctx;
    call->reply=xv_exchange(call->c,&call->wire);
}
XV_API xpc_object_t xpc_connection_send_message_with_reply_sync(xpc_connection_t x,
        xpc_object_t request) {
    XVConnection *c=xv_state(x);
    XVCall call;
#ifdef LAB_TRANSFER
    if(c->canceled || (c->active && !c->service)) return XT_INVALID;
#endif
    if(!c->active || c->canceled || !xv_pack(&call.wire,request)) return NULL;
    call.c=c;
    dispatch_sync_f(c->queue,&call,xv_sync_call);
    return call.reply;
}
XV_API void xpc_connection_send_message_with_reply(xpc_connection_t x,xpc_object_t request,
        dispatch_queue_t replyq,XVHandler handler) {
    XVConnection *c=xv_state(x);
    CHECK(c->active && !c->canceled && handler);
    dispatch_queue_t dest=replyq?replyq:c->queue;
    CHECK(mq_serial(dest));
    XVWire *snapshot=mfm_alloc(sizeof(*snapshot));
    CHECK(snapshot && xv_pack(snapshot,request));
    dispatch_retain(dest);
    xpc_retain(x);
    dispatch_async(c->queue,^{
        xpc_object_t result=xv_exchange(c,snapshot);
        mfm_free(snapshot);
        dispatch_async(dest,^{
            handler(result);
            if(result) xpc_release(result);
            xpc_release(x);
        });
        dispatch_release(dest);
    });
}
XV_API void xpc_connection_send_barrier(xpc_connection_t x,dispatch_block_t work) {
    XVConnection *c=xv_state(x);
    CHECK(c->active && !c->canceled);
    dispatch_async(c->queue,work);
}
XV_API void xpc_connection_cancel(xpc_connection_t x) {
    XVConnection *c=xv_state(x);
    if(c->canceled) return;
    c->canceled=true;
    xpc_retain(x);
    dispatch_async(c->queue,^{
        if(c->service) CHECK(!drop_send(c->service));
        c->service=0;
#ifdef LAB_ENDPOINTS
        if(c->inbox) CHECK(!drop_receive(c->inbox));
        if(c->directory) CHECK(!drop_send(c->directory));
        c->inbox=c->directory=0;
#endif
        if(c->handler) {
#ifdef LAB_TRANSFER
            c->handler(XT_INVALID);
#else
            xpc_object_t event=xpc_dictionary_create(NULL,NULL,0);
            xpc_dictionary_set_bool(event,"canceled",true);
            c->handler(event);
            xpc_release(event);
#endif
            Block_release(c->handler);
            c->handler=NULL;
        }
        xpc_release(x);
    });
}
#undef XV_API
