#include "../../bootstrap_api.h"

// Project bootstrap metadata is a fresh dictionary of service availability.
// Query the task's actual directory rather than copying its local port name.
__attribute__((used,noinline)) xpc_object_t xpc_copy_bootstrap(void) {
    Port reply=allocate_port(),bp=0;
    unsigned mask=0;
    CHECK(reply && !bootstrap(reply,&bp,0) && !drop_receive(reply));
    CHECK(!bs_query(bp,bs_info,BS_INBOX,0,NULL,&mask) && !drop_send(bp));
    xpc_object_t info=xpc_dictionary_create(NULL,NULL,0);
    xpc_dictionary_set_bool(info,"work",mask&2);
    xpc_dictionary_set_bool(info,"callback",mask&4);
    xpc_dictionary_set_bool(info,"inbox",mask&1);
    return info;
}
static void bs_control(Port service,Port reply,unsigned pid,unsigned op,unsigned index,
                       unsigned expected,unsigned count) {
    Body b={.name=BS_WORK,.serial=op,.value=index};
    Response out;
    CHECK(!call(service,reply,op,b,0,&out) && !out.right && out.body.pid==pid &&
          out.body.code==expected && out.body.value==count);
}
static void bs_result(Port port,unsigned pid,unsigned serial) {
    Wire w;
    Body b;
    Port extra=0;
    CHECK(!message(&w.buf,0,port) && w.buf.h.id==bs_job+100 &&
          w.buf.h.local==port && !w.buf.h.remote && !w.buf.h.voucher &&
          !decode(&w,&b,&extra) && !extra && !b.code && b.pid==pid &&
          b.serial==serial && b.value==2*(20+serial) && !drop_receive(port));
}
void run_bootstrap_lab(RpcClient *rpc) {
    Port bp=rpc->directory,callback=0,service=0,missing=42,answers[2];
    os_transaction_t client=os_transaction_create("client");
    CHECK(client && bs_lifetime.live==1);
    xpc_object_t before=xpc_copy_bootstrap();
    CHECK(xpc_dictionary_get_bool(before,"work") && xpc_dictionary_get_bool(before,"inbox") &&
          !xpc_dictionary_get_bool(before,"callback"));
    CHECK(bootstrap_look_up2(bp,BS_ALIAS,&missing,0,0)==bs_unknown && !missing);
    CHECK(bootstrap_look_up2(bp,BS_WORK,&missing,1,0)==bs_invalid && !missing);
    CHECK(bootstrap_look_up2(bp,"123456789012345678901234",&missing,0,0)==bs_invalid && !missing);
    CHECK(bootstrap_check_in(bp,BS_WORK,&missing)==bs_denied && !missing);
    CHECK(!bootstrap_check_in(bp,BS_INBOX,&callback) && callback);
    CHECK(bootstrap_check_in(bp,BS_INBOX,&missing)==bs_active && !missing);
    CHECK(!bs_make_send(callback) && !bootstrap_register2(bp,BS_ALIAS,callback,0));
    int duplicate=bootstrap_register2(bp,BS_ALIAS,callback,0);
    CHECK(duplicate==bs_exists && equal_bytes(bootstrap_strerror(duplicate),
          "Name already in use",sizeof("Name already in use")) && !drop_send(callback));
    CHECK(!bootstrap_look_up2(bp,BS_WORK,&service,0,0) && service);
    for(unsigned i=0;i<2;i++) {
        answers[i]=allocate_port();
        CHECK(answers[i]);
        Wire w;
        Body b={.name=BS_WORK,.serial=i+1,.pid=my_pid(),.value=21+i};
        encode(&w,(Header){COPY_SEND|(MAKE_ONCE<<8),0,service,answers[i],0,bs_job},b,0,0);
        CHECK(!message(&w.buf,SEND|QUEUE_CALL,0));
    }
    // Fork only after both sends succeeded. The worker checks in to the
    // same receive right and calls us through the newly published alias.
    unsigned pid=0,reaped=0;
    CHECK(!bs_query(bp,bs_start,BS_WORK,0,NULL,&pid) && pid && pid!=my_pid());
    Request ready;
    CHECK(!receive_request(callback,&ready) && ready.id==bs_ready && !ready.right &&
          ready.body.pid==pid && ready.body.value==2 && !answer(&ready,OK,2,0));
    Port control=allocate_port();
    CHECK(control);
    bs_control(service,control,pid,bs_drain,0,OK,2);
    bs_control(service,control,pid,bs_job,3,bs_active,2);
    bs_control(service,control,pid,bs_finish,2,OK,1);
    bs_result(answers[1],pid,2);
    bs_control(service,control,pid,bs_status,0,OK,1);
    bs_control(service,control,pid,bs_finish,1,OK,0);
    bs_result(answers[0],pid,1);
    CHECK(!drop_receive(control) && !drop_send(service));
    CHECK(!bs_query(bp,bs_wait,BS_WORK,0,NULL,&reaped) && reaped==pid);
    CHECK(bootstrap_look_up2(bp,BS_WORK,&missing,0,0)==bs_unknown && !missing);
    xpc_object_t after=xpc_copy_bootstrap();
    CHECK(!xpc_dictionary_get_bool(after,"work") && xpc_dictionary_get_bool(after,"callback") &&
          xpc_dictionary_get_bool(before,"work") && !xpc_equal(before,after));
    xpc_release(before);
    xpc_release(after);
    CHECK(!bs_query(bp,bs_done,BS_INBOX,0,NULL,NULL) && !drop_receive(callback));
    CHECK(bs_release(client) && !bs_lifetime.live);
}
