static void xo_types(void) {
    xpc_object_t x=xv_job(-21);
    xpc_object_t job=xpc_dictionary_get_value(x,"job");
    xpc_object_t a=xpc_dictionary_get_array(job,"args");
    CHECK(xpc_get_type(x)==&_xpc_type_dictionary && xpc_get_type(a)==&_xpc_type_array);
    CHECK(xpc_get_type(xpc_array_get_value(a,0))==&_xpc_type_int64);
    CHECK(xpc_get_type(xpc_array_get_value(a,1))==&_xpc_type_uint64);
    CHECK(xpc_get_type(xpc_array_get_value(a,2))==&_xpc_type_string);
    CHECK(xpc_get_type(xpc_dictionary_get_value(job,"on"))==&_xpc_type_bool);
    CHECK(xpc_get_type(xpc_dictionary_get_value(job,"ratio"))==&_xpc_type_double);
    xv_put(x,"none",xpc_null_create());
    xv_put(x,"stamp",xpc_date_create(INT64_MIN));
    xv_put(x,"id",xpc_uuid_create(xe_id));
    uint8_t bytes[128];
    for(unsigned i=0;i<sizeof(bytes);i++) bytes[i]=(uint8_t)(i*13);
    xpc_dictionary_set_data(x,"blob",bytes,sizeof(bytes));
    CHECK(xpc_get_type(xpc_dictionary_get_value(x,"id"))==&_xpc_type_uuid);
    CHECK(xpc_get_type(xpc_dictionary_get_value(x,"stamp"))==&_xpc_type_date);
    CHECK(xpc_get_type(xpc_dictionary_get_value(x,"blob"))==&_xpc_type_data);
    CHECK(xpc_get_type(xpc_dictionary_get_value(x,"none"))==&_xpc_type_null);
    CHECK(!xpc_dictionary_get_value(x,"missing") && !xpc_dictionary_create_reply(x));

    // This dictionary exceeds one wire frame. Copying it still succeeds.
    XVWire small;
    CHECK(!xv_pack(&small,x));
    xpc_object_t copy=xpc_copy(x);
    CHECK(copy && xpc_equal(copy,x) && xpc_equal(x,copy));
    xpc_object_t copy_job=xpc_dictionary_get_value(copy,"job");
    CHECK(copy_job!=job && xpc_dictionary_get_array(copy_job,"args")!=a);
    xpc_dictionary_set_value(x,"none",NULL);
    CHECK(!xpc_equal(x,copy));
    xv_put(x,"none",xpc_null_create());
    CHECK(xpc_equal(copy,x)); // Key order changed.
    bytes[127]^=1;
    xpc_dictionary_set_data(x,"blob",bytes,sizeof(bytes));
    CHECK(!xpc_equal(copy,x));
    bytes[127]^=1;
    xpc_dictionary_set_data(x,"blob",bytes,sizeof(bytes));
    CHECK(xpc_equal(copy,x));
    xpc_object_t first=xpc_retain(xpc_array_get_value(a,0));
    xpc_array_set_value(a,0,xpc_array_get_value(a,1));
    xpc_array_set_value(a,1,first);
    xpc_release(first);
    CHECK(!xpc_equal(copy,x));
    xpc_release(x);
    CHECK(xpc_int64_get_value(xpc_array_get_value(xpc_dictionary_get_array(copy_job,"args"),0))==-21);
    size_t n;
    const void *saved=xpc_dictionary_get_data(copy,"blob",&n);
    CHECK(n==sizeof(bytes) && equal_bytes(saved,bytes,n));
    xpc_release(copy);

    xpc_object_t signed_one=xpc_int64_create(1),unsigned_one=xpc_uint64_create(1);
    xpc_object_t flag=xpc_bool_create(true),real=xpc_double_create(1.0);
    CHECK(!xpc_equal(signed_one,unsigned_one) && !xpc_equal(flag,unsigned_one) &&
          !xpc_equal(real,signed_one));
    xpc_release(real);
    xpc_release(flag);
    xpc_release(unsigned_one);
    xpc_release(signed_one);
}

typedef struct {
    xpc_connection_t peer;
    xpc_object_t replies[2];
    unsigned count,closed;
} XOTrial;
static void xo_request_event(XOTrial *t,xpc_object_t request) {
    if(xpc_dictionary_get_bool(request,"canceled")) { t->closed++; return; }
    unsigned i=t->count++;
    CHECK(i<3 && xpc_dictionary_get_remote_connection(request)==t->peer);
    CHECK(xpc_dictionary_get_uint64(request,"i")==i+1);
    xpc_object_t plain=xpc_copy(request);
    CHECK(xpc_equal(plain,request) && !xpc_dictionary_get_remote_connection(plain) &&
          !xpc_dictionary_create_reply(plain));
    xpc_object_t reply=xpc_dictionary_create_reply(request);
    CHECK(reply && !xpc_dictionary_create_reply(request) && !xpc_dictionary_create_reply(reply));
    CHECK(!xpc_dictionary_get_count(reply) && xpc_dictionary_get_remote_connection(reply)==t->peer);
    xpc_object_t null=xpc_dictionary_get_value(plain,"v");
    CHECK(xpc_get_type(null)==&_xpc_type_null);
    xpc_dictionary_set_uint64(reply,"i",i+1);
    xpc_dictionary_set_value(reply,"v",null);
    xpc_release(plain);
    CHECK(xpc_equal(reply,request));
    if(i<2) t->replies[i]=reply;
    else xpc_release(reply); // The requester must receive MACH_NOTIFY_SEND_ONCE.
}
void run_xpc_objects(xpc_connection_t named,dispatch_queue_t q) {
    xo_types();
    XOTrial state={0},*t=&state;
    xpc_connection_t listener=xpc_connection_create(NULL,q);
    CHECK(xpc_get_type(listener)==&_xpc_type_connection && !xpc_copy(listener));
    xpc_connection_set_event_handler(listener,^(xpc_object_t peer){
        if(xpc_dictionary_get_bool(peer,"canceled")) { t->closed++; return; }
        CHECK(!t->peer && xpc_get_type(peer)==&_xpc_type_connection);
        t->peer=xpc_retain(peer);
        xpc_connection_set_event_handler(peer,^(xpc_object_t msg){ xo_request_event(t,msg); });
        xpc_connection_activate(peer);
    });
    xpc_connection_activate(listener);
    xpc_object_t ep=xpc_endpoint_create(listener);
    CHECK(xpc_get_type(ep)==&_xpc_type_endpoint);
    XVConnection *service=xv_state(named);
    Port ack=allocate_port();
    CHECK(ack);
    Packet p;
    Dict empty;
    reset_dict(&empty);
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,service->service,ack,0,xo_invite},
                &empty,91,ep->endpoint);
    xe_pump(listener);
    CHECK(!message(&p.buf,SEND|QUEUE_CALL,0));
    xpc_release(ep);
    mq_drain(q);
    CHECK(t->peer && xpc_connection_get_pid(t->peer)==service->pid);
    for(unsigned i=0;i<3;i++) xe_pump(t->peer);
    mq_drain(q);
    CHECK(t->count==3);
    for(int i=1;i>=0;i--) {
        xpc_object_t reply=t->replies[i];
        CHECK(!xo_send_reply(named,reply)); // Mismatched peer cannot consume it.
        xpc_object_t copy=xpc_copy(reply);
        CHECK(xpc_equal(copy,reply) && !xpc_dictionary_get_remote_connection(copy));
        xpc_release(copy);
        xpc_connection_send_message(t->peer,reply);
        CHECK(!xo_send_reply(t->peer,reply));
        xpc_release(reply);
    }
    mq_drain(q);
    CHECK(!message(&p.buf,0,ack));
    Header h=p.buf.h;
    Envelope result;
    uint64_t pid,matched;
    CHECK(h.local==ack && !h.remote && !h.voucher && h.id==RESPONSE_ID &&
          decode_dict(&p,&result) && !result.port && result.serial==91 &&
          get_number(&result.dict,"pid",&pid) && pid==service->pid &&
          get_number(&result.dict,"matched",&matched) && matched==2 &&
          is_bool(&result.dict,"abandoned",1) && !drop_receive(ack));
    xe_cancel_peer(t->peer,q);
    xe_cancel_peer(listener,q);
    CHECK(t->closed==2);
}
