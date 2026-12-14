#include "../../endpoint_wire.h"
enum { xe_named=1,xe_listener,xe_outgoing,xe_incoming };

// Named connections use the guest's private service directory. Anonymous
// endpoints carry only a send right and can never trigger a fresh lookup.
XV_API xpc_connection_t xpc_connection_create(const char *name,dispatch_queue_t q) {
    if(!mq_serial(q)) return NULL;
    xpc_connection_t x;
    if(name) {
        x=xpc_connection_create_mach_service(name,q,0);
        if(!x) return NULL;
        XVConnection *c=x->connection;
        c->role=xe_named;
        c->directory=xv_registry->directory;
        c->manager=xv_registry->manager;
        c->generation=xv_registry->generation;
        CHECK(c->directory && !trap8(MOD_REFS,self_task(),c->directory,0,1,0,0,0,0));
    } else {
        x=xv_connection_new(q);
        XVConnection *c=x->connection;
        c->role=xe_listener;
        c->inbox=allocate_port();
        CHECK(c->inbox);
    }
    return x;
}
XV_API xpc_object_t xpc_endpoint_create(xpc_connection_t listener) {
    XVConnection *c=xv_state(listener);
    if(c->role!=xe_listener || c->canceled) return NULL;
    CHECK(!trap8(-21,self_task(),c->inbox,c->inbox,MAKE_SEND,0,0,0,0));
    xpc_object_t ep=xv_new(XV_ENDPOINT);
    ep->endpoint=c->inbox;
    return ep;
}
XV_API xpc_connection_t xpc_connection_create_from_endpoint(xpc_object_t ep) {
    if(!ep || ep->kind!=XV_ENDPOINT ||
       trap8(MOD_REFS,self_task(),ep->endpoint,0,1,0,0,0,0)) return NULL;
    xpc_connection_t x=xv_connection_new(NULL);
    XVConnection *c=x->connection;
    c->role=xe_outgoing;
    c->service=ep->endpoint;
    c->inbox=allocate_port();
    CHECK(c->inbox);
    return x;
}
XV_API void xpc_connection_set_target_queue(xpc_connection_t x,dispatch_queue_t q) {
    XVConnection *c=xv_state(x);
    CHECK(!c->active && !c->canceled && mq_serial(q));
    dispatch_retain(q);
    if(c->queue) dispatch_release(c->queue);
    c->queue=q;
}
static bool xe_lookup(XVConnection *c) {
    Port reply=allocate_port();
    if(!reply) return false;
    Body query={.name=SCALE_NAME,.serial=c->generation+1};
    Response answer;
    int rc=call(c->directory,reply,LOOKUP,query,0,&answer);
    CHECK(!drop_receive(reply));
    if(rc) return false;
    if(answer.body.pid!=c->manager || answer.body.code!=OK || !answer.right ||
       !answer.body.value || answer.body.value==my_pid() || answer.body.value==c->pid) {
        if(answer.right) CHECK(!drop_send(answer.right));
        return false;
    }
    c->generation++;
    c->pid=answer.body.value;
    c->service=answer.right;
    return true;
}
static void xe_activate(XVConnection *c) {
    if(c->role==xe_named) {
        CHECK(xe_lookup(c));
    } else if(c->role==xe_outgoing) {
        Port listener=c->service,peer=0;
        int ok=xe_connect(listener,c->inbox,&peer,&c->pid);
        CHECK(!drop_send(listener));
        c->service=peer;
        if(!ok) return;
    }
    c->active=true;
}
static void xe_interrupted(XVConnection *c) {
    CHECK(!drop_send(c->service));
    c->service=0;
#ifdef LAB_TRANSFER
    c->handler(XT_INTERRUPTED);
#else
    xpc_object_t event=xpc_dictionary_create(NULL,NULL,0);
    xpc_dictionary_set_bool(event,"interrupted",true);
    xpc_dictionary_set_uint64(event,"pid",c->pid);
    c->handler(event);
    xpc_release(event);
#endif
    // The earlier request may have run. Resolve once for subsequent work
    // without replaying it or reporting a successful reply.
    if(!xe_lookup(c)) c->pid=0;
}

static void xe_incoming_peer(XVConnection *listener,const Envelope *e,Port reply) {
    uint64_t pid;
    CHECK(reply && e->port && e->serial==1 && e->dict.count==1 &&
          get_number(&e->dict,"pid",&pid) && pid && pid<=UINT32_MAX);
    xpc_connection_t peer=xv_connection_new(listener->queue);
    XVConnection *p=peer->connection;
    p->role=xe_incoming;
    p->configurator=pthread_self();
    p->service=e->port;
    p->pid=pid;
    p->inbox=allocate_port();
    CHECK(p->inbox);
    listener->handler(peer);
    p->configurator=NULL;
    CHECK(p->active && p->handler);
    Packet packet;
    Dict hello;
    reset_dict(&hello);
    CHECK(put_number(&hello,"pid",my_pid()));
    encode_dict(&packet,(Header){ONCE,0,reply,0,0,xe_accept},&hello,1,p->inbox);
    packet.with_port.descriptor.disposition=MAKE_SEND;
    CHECK(!message(&packet.buf,SEND|QUEUE_CALL,0));
    // The listener retains each peer it accepts until explicit cancellation.
    xpc_release(peer);
}

// Schedule one bounded receive, with no idle worker left blocking between
// tests. The listener delivers a connection, the peer delivers dictionaries.
static void xe_pump(xpc_connection_t x) {
    XVConnection *c=xv_state(x);
    CHECK(c->active && !c->canceled && c->inbox);
    xpc_retain(x);
    dispatch_async(c->queue,^{
        Packet p;
        CHECK(!message(&p.buf,0,c->inbox));
        Header h=p.buf.h;
        Envelope e;
        CHECK(h.local==c->inbox && !h.voucher && decode_dict(&p,&e));
        if(c->role==xe_listener) {
            CHECK(h.id==xe_open && (h.bits&31)==ONCE);
            xe_incoming_peer(c,&e,h.remote);
#ifdef LAB_TRANSFER
        } else if(h.id==xt_request || h.id==xt_shutdown) {
            CHECK(c->role==xe_incoming && !c->draining && e.serial==++c->received);
            if(h.id==xt_shutdown) {
                CHECK(!h.remote && !e.port && !e.dict.count);
                c->draining=true;
                c->handler(XT_IMMINENT);
            } else {
                CHECK(h.remote && (h.bits&31)==ONCE && e.port && e.dict.count==1 &&
                      is_text(&e.dict,"key","file"));
                xpc_object_t request=xpc_dictionary_create(NULL,NULL,0);
                xv_put(request,"file",xt_file(e.port));
                request->route=xo_context(x,h.remote,e.serial,false);
                c->handler(request);
                xpc_release(request);
            }
#endif
        } else {
#ifdef LAB_TRANSFER
            CHECK(!c->draining);
#endif
            Slice s;
            XVTree tree;
#ifdef LAB_OBJECTS
            CHECK((h.id==xe_event && !h.remote) ||
                  (h.id==xo_request && h.remote && (h.bits&31)==ONCE));
#else
            CHECK(h.id==xe_event && !h.remote);
#endif
            CHECK(!e.port &&
                  e.serial==++c->received && e.dict.count==1 &&
                  get_field(&e.dict,"tree",DATA,&s) && xv_validate(&tree,s));
            xpc_object_t event=xv_unpack(&tree,s.data,0);
#ifdef LAB_OBJECTS
            event->route=xo_context(x,h.remote,e.serial,false);
#endif
            c->handler(event);
            xpc_release(event);
        }
        xpc_release(x);
    });
}
XV_API void xpc_connection_send_message(xpc_connection_t x,xpc_object_t event) {
#ifdef LAB_OBJECTS
    if(event->route && event->route->outgoing) {
        CHECK(xo_send_reply(x,event));
        return;
    }
#endif
    XVConnection *c=xv_state(x);
    CHECK(c->active && !c->canceled && (c->role==xe_outgoing || c->role==xe_incoming));
    XVWire *w=mfm_alloc(sizeof(*w));
    CHECK(w && xv_pack(w,event));
    xpc_retain(x);
    dispatch_async(c->queue,^{
        CHECK(xe_post(c->service,(Slice){w->bytes,w->len},++c->serial));
        mfm_free(w);
        xpc_release(x);
    });
}
