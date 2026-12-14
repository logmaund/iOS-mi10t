// Immortal events are process-local. They cannot arrive in a value tree.
struct XDObject _xpc_error_connection_interrupted={.kind=XV_ERROR,.bits=1};
struct XDObject _xpc_error_connection_invalid={.kind=XV_ERROR,.bits=2};
struct XDObject _xpc_error_termination_imminent={.kind=XV_ERROR,.bits=3};
#define XT_INTERRUPTED (&_xpc_error_connection_interrupted)
#define XT_INVALID (&_xpc_error_connection_invalid)
#define XT_IMMINENT (&_xpc_error_termination_imminent)

static xpc_object_t xt_file(Port port) {
    xpc_object_t value=xv_new(XV_FD);
    value->endpoint=port;
    return value;
}
XV_API void xpc_dictionary_set_fd(xpc_object_t dict,const char *key,int fd) {
    Port p=0;
    if(fd<0 || syscall6(xt_makeport,fd,(long)&p,0,0,0,0)) return;
    xv_put(dict,key,xt_file(p));
}
XV_API int xpc_dictionary_dup_fd(xpc_object_t dict,const char *key) {
    xpc_object_t value=xpc_dictionary_get_value(dict,key);
    if(!value || value->kind!=XV_FD) return -1;
    long fd=syscall6(xt_makefd,value->endpoint,0,0,0,0,0);
    return fd<0?-1:(int)fd;
}

// Hold the fileport until the queued send copies its right. The callback
// may already have closed every fd and released the reply by then.
static bool xt_send_file(XOContext *route,xpc_object_t reply,xpc_object_t file) {
    if(reply->count!=1) return false;
    Port once=__atomic_exchange_n(&route->right,0,__ATOMIC_ACQ_REL);
    if(!once) return false;
    unsigned serial=route->serial;
    XVConnection *c=route->peer->connection;
    xpc_retain(file);
    dispatch_async(c->queue,^{
        Dict d;
        Packet packet;
        reset_dict(&d);
        CHECK(put_text(&d,"key","file"));
        encode_dict(&packet,(Header){ONCE,0,once,0,0,xt_response},&d,serial,file->endpoint);
        CHECK(!message(&packet.buf,SEND|QUEUE_CALL,0));
        xpc_release(file);
    });
    return true;
}

static bool xt_reserve(xpc_object_t d) {
    if(!d || d->kind!=XV_DICT || !d->route || d->route->outgoing ||
       !__atomic_load_n(&d->route->right,__ATOMIC_ACQUIRE)) return false;
    uintptr_t free_owner=0;
    return __atomic_compare_exchange_n(&d->route->owner,&free_owner,1,false,
                                       __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
XV_API void xpc_dictionary_handoff_reply(xpc_object_t request,dispatch_queue_t queue,
                                         dispatch_block_t work) {
    if(!work || !mq_serial(queue) || !xt_reserve(request)) return;
    xpc_retain(request);
    dispatch_async(queue,^{
        __atomic_store_n(&request->route->owner,(uintptr_t)pthread_self(),__ATOMIC_RELEASE);
        work();
        // An unused handoff must notify the requester even if the original
        // dictionary is still retained elsewhere.
        __atomic_store_n(&request->route->owner,2,__ATOMIC_RELEASE);
        Port unused=__atomic_exchange_n(&request->route->right,0,__ATOMIC_ACQ_REL);
        if(unused) CHECK(!drop_send(unused));
        xpc_release(request);
    });
}
