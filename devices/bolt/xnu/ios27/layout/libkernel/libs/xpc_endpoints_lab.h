// Endpoint test uses real Mach inboxes. The second peer is in a separate
// process and has no access to the listener object or client heap.
typedef struct {
    xpc_connection_t peers[2];
    unsigned accepted,deliveries,returned,canceled,interrupted;
    unsigned first_pid;
} XETrial;
static const uint8_t xe_id[16]={0,0xff,0x82,1,2,3,0x41,0x75,0x80,0,9,0xfe,10,11,12,13};
static xpc_object_t xe_job(int64_t stamp) {
    uint8_t bytes[16];
    dict_copy(bytes,xe_id,16);
    xpc_object_t job=xpc_dictionary_create(NULL,NULL,0);
    xpc_object_t a=xpc_array_create_empty(),arg=xpc_int64_create(-7);
    xpc_array_append_value(a,arg);
    xpc_release(arg);
    xv_put(job,"args",a);
    xpc_object_t d=xpc_dictionary_create(NULL,NULL,0);
    xv_put(d,"job",job);
    xv_put(d,"id",xpc_uuid_create(bytes));
    bytes[0]=33;
    xv_put(d,"time",xpc_date_create(stamp));
    CHECK(!xpc_uuid_get_bytes(xpc_dictionary_get_value(d,"time")));
    return d;
}
static void xe_check(xpc_object_t d,int64_t stamp,int64_t arg) {
    CHECK(d && xpc_dictionary_get_count(d)==3);
    xpc_object_t a=xpc_dictionary_get_array(xpc_dictionary_get_value(d,"job"),"args");
    const uint8_t *uuid=xpc_uuid_get_bytes(xpc_dictionary_get_value(d,"id"));
    CHECK(uuid && equal_bytes(uuid,xe_id,16) && xpc_array_get_count(a)==1 &&
          xpc_int64_get_value(xpc_array_get_value(a,0))==arg);
    xpc_object_t date=xpc_dictionary_get_value(d,"time");
    CHECK(date && date->kind==XV_DATE && xpc_date_get_value(date)==stamp);
}
static void xe_send_invitation(XVConnection *c,xpc_object_t ep,xpc_object_t d) {
    XVWire w;
    Dict fields;
    Packet p;
    reset_dict(&fields);
    CHECK(xv_pack(&w,d) && put_data(&fields,"tree",w.bytes,w.len));
    Port reply=allocate_port();
    CHECK(reply);
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,c->service,reply,0,xe_invite},
                &fields,81,ep->endpoint);
    CHECK(!message(&p.buf,SEND|QUEUE_CALL,reply));
    Header h=p.buf.h;
    Envelope e;
    uint64_t pid;
    CHECK(h.id==RESPONSE_ID && h.local==reply && !h.remote && !(h.bits&COMPLEX) &&
          decode_dict(&p,&e) && e.serial==81 && get_number(&e.dict,"pid",&pid) &&
          pid==c->pid && !drop_receive(reply));
}
static void xe_cancel_peer(xpc_connection_t peer,dispatch_queue_t q) {
    xpc_connection_cancel(peer);
    xpc_release(peer);
    mq_drain(q);
}
static void xe_listener_trial(XETrial *t,xpc_connection_t named,dispatch_queue_t q) {
    dispatch_queue_t inbound=dispatch_queue_create("endpoint.listener",NULL);
    CHECK(inbound && inbound!=q);
    xpc_connection_t listener=xpc_connection_create(NULL,inbound);
    xpc_connection_set_event_handler(listener,^(xpc_object_t peer){
        if(xv_canceled(peer)) { t->canceled++; return; }
        CHECK(peer->kind==XV_CONN && t->accepted<2 && pthread_self()!=initial);
        unsigned index=t->accepted++;
        t->peers[index]=xpc_retain(peer);
        xpc_connection_set_event_handler(peer,^(xpc_object_t event){
            if(xv_canceled(event)) { t->canceled++; return; }
            CHECK(t->deliveries==index);
            xe_check(event,index?INT64_MAX:-1,-7);
            t->deliveries++;
        });
        xpc_connection_activate(peer);
    });
    xpc_connection_activate(listener);
    xpc_object_t ep=xpc_endpoint_create(listener);
    CHECK(ep && !xpc_endpoint_create(named));
    xpc_connection_t local=xpc_connection_create_from_endpoint(ep);
    CHECK(local);
    xpc_connection_set_target_queue(local,q);
    xpc_connection_set_event_handler(local,^(xpc_object_t event){
        if(xv_canceled(event)) { t->canceled++; return; }
        xe_check(event,INT64_MIN,-7);
        t->returned++;
    });
    xe_pump(listener);
    xpc_connection_activate(local);
    mq_drain(inbound);
    CHECK(t->accepted==1 && xpc_connection_get_pid(local)==my_pid());
    xpc_object_t a=xe_job(-1),b=xe_job(INT64_MIN);
    xpc_connection_send_message(local,a);
    xpc_connection_send_message(t->peers[0],b);
    xpc_release(a);
    xpc_release(b);
    xe_pump(local);
    xe_pump(t->peers[0]);
    mq_drain(q);
    mq_drain(inbound);
    CHECK(t->deliveries==1 && t->returned==1);

    xe_pump(listener);
    xpc_object_t remote=xe_job(INT64_MAX);
    xe_send_invitation(xv_state(named),ep,remote);
    xpc_release(remote);
    mq_drain(inbound);
    CHECK(t->accepted==2 && xpc_connection_get_pid(t->peers[1])==t->first_pid);
    xe_pump(t->peers[1]);
    mq_drain(inbound);
    CHECK(t->deliveries==2);
    xe_cancel_peer(t->peers[1],inbound);
    xe_cancel_peer(t->peers[0],inbound);
    xe_cancel_peer(local,q);
    xe_cancel_peer(listener,inbound);
    CHECK(t->canceled==4 && !xpc_connection_create_from_endpoint(ep));
    xpc_release(ep);
    dispatch_release(inbound);
}
#ifdef LAB_OBJECTS
#include "xpc_objects_lab.h"
#ifdef LAB_TRANSFER
#include "xpc_transfer_lab.h"
#ifdef LAB_REGISTRY
#include "bootstrap_lab.h"
#endif
#endif
#endif
void run_xpc_endpoints(RpcClient *rpc) {
    XETrial trial={0},*t=&trial;
    dispatch_queue_t q=dispatch_queue_create("endpoint.service",NULL);
    CHECK(q && !rpc->service && rpc->generation==2);
    xv_registry=rpc;
    xpc_connection_t named=xpc_connection_create(SCALE_NAME,q);
    xv_registry=NULL;
    CHECK(named);
    xpc_connection_set_event_handler(named,^(xpc_object_t event){
        if(xv_canceled(event)) { t->canceled++; return; }
#ifdef LAB_TRANSFER
        CHECK(event==XT_INTERRUPTED && xpc_get_type(event)==&_xpc_type_error &&
              event!=XT_INVALID && event!=XT_IMMINENT && !t->interrupted);
#else
        CHECK(xpc_dictionary_get_bool(event,"interrupted") &&
              xpc_dictionary_get_uint64(event,"pid")==t->first_pid && !t->interrupted);
#endif
        t->interrupted++;
    });
    xpc_connection_activate(named);
    t->first_pid=xpc_connection_get_pid(named);
    CHECK(t->first_pid && t->first_pid!=rpc->provider);
    xe_listener_trial(t,named,q);
#ifdef LAB_OBJECTS
    run_xpc_objects(named,q);
#ifdef LAB_TRANSFER
    run_xpc_transfer(named,q);
#endif
#endif

    xpc_object_t request=xe_job(-1234567890123456789LL);
    xpc_object_t reply=xpc_connection_send_message_with_reply_sync(named,request);
    xe_check(reply,-1234567890123456789LL,-14);
    xpc_release(reply);
#ifdef LAB_TRANSFER
    reply=xpc_connection_send_message_with_reply_sync(named,request);
    CHECK(reply==XT_INTERRUPTED && xpc_copy(reply)==reply);
    xpc_release(reply);
#else
    CHECK(!xpc_connection_send_message_with_reply_sync(named,request));
#endif
    unsigned replacement=xpc_connection_get_pid(named);
    CHECK(t->interrupted==1 && replacement && replacement!=t->first_pid);
    xpc_release(request);
    request=xe_job(1735689600123456789LL);
    reply=xpc_connection_send_message_with_reply_sync(named,request);
    xe_check(reply,1735689600123456789LL,-14);
    xpc_release(request);
    xpc_release(reply);
    XVConnection *c=xv_state(named);
    CHECK(c->serial==3 && c->generation==4 && !c->rejected);

    Dict stop_request;
    Envelope ack;
    Port inbox=allocate_port();
    reset_dict(&stop_request);
    CHECK(inbox && put_text(&stop_request,"op","stop") &&
          transact(c->service,inbox,&stop_request,&ack) && !ack.port &&
          is_bool(&ack.dict,"ok",1) && !drop_receive(inbox));
#ifdef LAB_TRANSFER
    xpc_connection_cancel(named);
    request=xe_job(0);
    CHECK(xpc_connection_send_message_with_reply_sync(named,request)==XT_INVALID);
    xpc_release(request);
#endif
    xe_cancel_peer(named,q);
    CHECK(t->canceled==5 && t->interrupted==1);
#ifdef LAB_REGISTRY
    run_bootstrap_lab(rpc);
#endif
    dispatch_release(q);
}
