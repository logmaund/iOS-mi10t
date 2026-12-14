typedef struct {
    xpc_connection_t peer;
    unsigned pending,ran,shutdown,invalid,duplicates;
    xpc_object_t held;
} XTTrial;

static void xt_return_file(xpc_object_t request,xpc_connection_t peer) {
    CHECK(xpc_get_type(xpc_dictionary_get_value(request,"file"))==&_xpc_type_fd);
    XVWire wire;
    CHECK(!xv_pack(&wire,request) && xpc_dictionary_dup_fd(request,"missing")==-1);
    xpc_object_t copy=xpc_copy(request);
    CHECK(copy && xpc_equal(copy,request) && !xpc_dictionary_create_reply(copy));
    int a=xpc_dictionary_dup_fd(request,"file");
    int b=xpc_dictionary_dup_fd(copy,"file");
    CHECK(a>=0 && b>=0 && a!=b);
    xpc_release(copy);
    uint32_t magic=0,cpu=0;
    CHECK(syscall6(SYS_read,a,(long)&magic,4,0,0,0)==4 && magic==0xfeedfacf);
    CHECK(!syscall6(SYS_close,a,0,0,0,0,0));
    CHECK(syscall6(SYS_read,b,(long)&cpu,4,0,0,0)==4 && cpu==0x0100000c);
    xpc_object_t reply=xpc_dictionary_create_reply(request);
    CHECK(reply && !xpc_dictionary_create_reply(request));
    xpc_dictionary_set_uint64(reply,"file",b);
    CHECK(xpc_dictionary_dup_fd(reply,"file")==-1);
    xpc_dictionary_set_fd(reply,"file",b);
    CHECK(!syscall6(SYS_close,b,0,0,0,0,0));
    CHECK(xpc_get_type(xpc_dictionary_get_value(reply,"file"))==&_xpc_type_fd);
    xpc_dictionary_set_bool(reply,"extra",true);
    CHECK(!xo_send_reply(peer,reply));
    xpc_dictionary_set_value(reply,"extra",NULL);
    xpc_connection_send_message(peer,reply);
    CHECK(!xo_send_reply(peer,reply));
    xpc_release(reply);
}

void run_xpc_transfer(xpc_connection_t named,dispatch_queue_t q) {
    XTTrial trial={0},*t=&trial;
    dispatch_queue_t worker=dispatch_queue_create("xpc.handoff",NULL);
    CHECK(worker && worker!=q);
    dispatch_suspend(worker);
    xpc_connection_t listener=xpc_connection_create(NULL,q);
    xpc_connection_set_event_handler(listener,^(xpc_object_t peer){
        if(xv_canceled(peer)) { t->invalid++; return; }
        CHECK(!t->peer && peer->kind==XV_CONN);
        t->peer=xpc_retain(peer);
        xpc_connection_set_event_handler(peer,^(xpc_object_t request){
            if(xv_canceled(request)) { t->invalid++; return; }
            if(request==XT_IMMINENT) {
                CHECK(xpc_get_type(request)==&_xpc_type_error && t->pending==2 &&
                      !t->ran && !t->shutdown);
                t->shutdown++;
                return;
            }
            unsigned index=t->pending++;
            CHECK(index<2 && xpc_dictionary_get_remote_connection(request)==t->peer);
            if(index) t->held=xpc_retain(request);
            xpc_dictionary_handoff_reply(request,worker,^{
                CHECK(t->shutdown==1 && t->ran==index && pthread_self()!=initial);
                if(!index) xt_return_file(request,t->peer);
                t->ran++;
            });
            CHECK(!xpc_dictionary_create_reply(request));
            xpc_dictionary_handoff_reply(request,worker,^{ t->duplicates++; });
        });
        xpc_connection_activate(peer);
    });
    xpc_connection_activate(listener);
    xpc_object_t ep=xpc_endpoint_create(listener);
    XVConnection *service=xv_state(named);
    Port ack=allocate_port();
    CHECK(ack && ep);
    Packet p;
    Dict empty;
    reset_dict(&empty);
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,service->service,ack,0,xt_invite},
                &empty,92,ep->endpoint);
    xe_pump(listener);
    CHECK(!message(&p.buf,SEND|QUEUE_CALL,0));
    xpc_release(ep);
    mq_drain(q);
    CHECK(t->peer && xpc_connection_get_pid(t->peer)==service->pid);
    for(unsigned i=0;i<3;i++) xe_pump(t->peer);
    mq_drain(q);
    CHECK(t->pending==2 && t->shutdown==1 && !t->ran && !t->invalid);
    dispatch_resume(worker);
    mq_drain(worker);
    mq_drain(q);
    CHECK(!t->duplicates && t->ran==2 && t->held && !xpc_dictionary_create_reply(t->held));
    CHECK(!message(&p.buf,0,ack));
    Header h=p.buf.h;
    Envelope result;
    uint64_t pid,offset;
    CHECK(h.local==ack && !h.remote && !h.voucher && h.id==RESPONSE_ID &&
          decode_dict(&p,&result) && !result.port && result.serial==92 &&
          result.dict.count==3 && get_number(&result.dict,"pid",&pid) && pid==service->pid &&
          get_number(&result.dict,"offset",&offset) && offset==8 &&
          is_bool(&result.dict,"abandoned",1) && !drop_receive(ack));
    xpc_release(t->held);
    xe_cancel_peer(t->peer,q);
    xe_cancel_peer(listener,q);
    CHECK(t->invalid==2);
    dispatch_release(worker);
}
