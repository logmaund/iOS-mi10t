// Valid job with a nested heterogeneous argument list. The remote process
// doubles its signed input and preserves the remaining typed fields.
static bool xv_canceled(xpc_object_t event) {
#ifdef LAB_TRANSFER
    return event==XT_INVALID && xpc_get_type(event)==&_xpc_type_error;
#else
    return xpc_dictionary_get_bool(event,"canceled");
#endif
}
typedef struct { unsigned callbacks,barriers,cancels,finalized,visited; } XVTrial;
static xpc_object_t xv_job(int64_t n) {
    xpc_object_t d=xpc_dictionary_create(NULL,NULL,0);
    xpc_object_t job=xpc_dictionary_create(NULL,NULL,0);
    xpc_object_t a=xpc_array_create_empty();
    xpc_object_t input=xpc_int64_create(n);
    xpc_array_append_value(a,input);
    xpc_release(input);
    xpc_array_set_uint64(a,SIZE_MAX,1);
    xpc_array_set_uint64(a,1,UINT64_MAX);
    char label[]="Mi \xe2\x98\x83";
    xpc_object_t name=xpc_string_create(label);
    label[0]='X';
    xpc_array_append_value(a,name);
    xpc_release(name);
    xv_put(job,"args",a);
    xpc_dictionary_set_bool(job,"on",true);
    xv_put(job,"ratio",xpc_double_create(-3.25));
    xpc_dictionary_set_uint64(job,"id",UINT64_MAX-1);
    xv_put(d,"job",job);
    xpc_dictionary_set_string(d,"name","scale");
    xpc_dictionary_set_int64(d,"t",INT64_MIN);
    CHECK(!xv_insertable(job,d));
    return d;
}
static void xv_check_job(xpc_object_t d,int64_t expected) {
    CHECK(d && xpc_dictionary_get_count(d)==3);
    xpc_object_t job=xpc_dictionary_get_value(d,"job");
    xpc_object_t a=xpc_dictionary_get_array(job,"args");
    CHECK(xpc_array_get_count(a)==3 && !xpc_array_get_value(a,3));
    CHECK(xpc_int64_get_value(xpc_array_get_value(a,0))==expected);
    CHECK(xpc_uint64_get_value(xpc_array_get_value(a,1))==UINT64_MAX);
    CHECK(xpc_string_get_length(xpc_array_get_value(a,2))==6 &&
          equal_bytes(xpc_array_get_string(a,2),"Mi \xe2\x98\x83",7));
    CHECK(xpc_dictionary_get_bool(job,"on") && xpc_dictionary_get_double(job,"ratio")==-3.25);
    CHECK(xpc_dictionary_get_uint64(job,"id")==UINT64_MAX-1 &&
          xpc_dictionary_get_int64(d,"t")==INT64_MIN);
    CHECK(equal_bytes(xpc_dictionary_get_string(d,"name"),"scale",6));
    CHECK(!xpc_dictionary_get_array(d,"name") && !xpc_array_get_string(a,1) &&
          !xpc_dictionary_get_int64(job,"id") && !xpc_dictionary_get_string(job,"missing"));
}
static void xv_final(void *p) {
    XVTrial *t=p;
    CHECK(pthread_self()!=initial && t->cancels==1 && t->callbacks==2);
    t->finalized++;
}
static void xv_bad(XVConnection *c,const uint8_t *p,unsigned n) {
    XVCall call;
    call.c=c;
    call.wire.len=n;
    dict_copy(call.wire.bytes,p,n);
    unsigned before=c->rejected;
    dispatch_sync_f(c->queue,&call,xv_sync_call);
    CHECK(!call.reply && c->rejected==before+1);
}
static void xv_rejections(xpc_connection_t x) {
    XVConnection *c=xv_state(x);
    const uint8_t duplicate[]={XV_DICT,2,1,'a',XV_BOOL,1,1,'a',XV_BOOL,0};
    const uint8_t truncated[]={XV_DICT,1,1,'a',XV_INT,1};
    const uint8_t utf[]={XV_DICT,1,1,'a',XV_STRING,2,0xc0,0xaf};
    const uint8_t deep[]={XV_DICT,1,1,'a',XV_ARRAY,1,XV_ARRAY,1,XV_ARRAY,1,
                          XV_ARRAY,1,XV_ARRAY,1,XV_BOOL,1};
    xv_bad(c,duplicate,sizeof(duplicate));
    xv_bad(c,truncated,sizeof(truncated));
    xv_bad(c,utf,sizeof(utf));
    xv_bad(c,deep,sizeof(deep));
    xpc_object_t big=xv_job(INT64_MAX);
    CHECK(!xpc_connection_send_message_with_reply_sync(x,big) && c->rejected==5);
    xpc_release(big);
    CHECK(!xpc_string_create("\xed\xa0\x80"));
}
void run_xpc_values(RpcClient *rpc) {
    XVTrial trial={0},*t=&trial;
    dispatch_queue_t q=dispatch_queue_create("xpc.transport",NULL);
    dispatch_queue_t replies=dispatch_queue_create("xpc.replies",NULL);
    CHECK(q && replies && q!=replies);
    xv_registry=rpc;
    CHECK(!xpc_connection_create_mach_service(UNKNOWN_NAME,q,0));
    xpc_connection_t x=xpc_connection_create_mach_service(SCALE_NAME,q,0);
    CHECK(x && !xpc_connection_get_pid(x));
    xpc_connection_set_context(x,t);
    CHECK(xpc_connection_get_context(x)==t);
    xpc_connection_set_finalizer_f(x,xv_final);
    xpc_connection_set_event_handler(x,^(xpc_object_t event){
        CHECK(xv_canceled(event) && t->barriers==1 && !t->cancels);
        t->cancels++;
    });
    xpc_object_t request=xv_job(-21);
    CHECK(!xpc_connection_send_message_with_reply_sync(x,request));
    xpc_connection_activate(x);
    xpc_connection_activate(x);
    CHECK(xpc_connection_get_pid(x)==rpc->provider);
    xv_registry=NULL;
    xv_rejections(x);
    xpc_object_t response=xpc_connection_send_message_with_reply_sync(x,request);
    xv_check_job(response,-42);
    CHECK(xpc_dictionary_apply(response,^bool(const char *key,xpc_object_t value){
        t->visited++;
        return xpc_dictionary_get_value(response,key)==value;
    }) && t->visited==3);
    xpc_object_t a=xpc_dictionary_get_array(xpc_dictionary_get_value(response,"job"),"args");
    CHECK(!xpc_array_apply(a,^bool(size_t index,xpc_object_t value){
        CHECK(value==xpc_array_get_value(a,index));
        t->visited++;
        return index!=1;
    }) && t->visited==5);
    xpc_release(response);

    // Neither send can start until the caller has edited and dropped the graph.
    dispatch_suspend(q);
    dispatch_suspend(replies);
    xpc_connection_send_message_with_reply(x,request,replies,^(xpc_object_t result){
        CHECK(pthread_self()!=initial && !t->callbacks);
        xv_check_job(result,-42);
        t->callbacks++;
    });
    a=xpc_dictionary_get_array(xpc_dictionary_get_value(request,"job"),"args");
    xpc_object_t input=xpc_int64_create(39);
    xpc_array_set_value(a,0,input);
    xpc_release(input);
    xpc_connection_send_message_with_reply(x,request,replies,^(xpc_object_t result){
        CHECK(t->callbacks==1);
        xv_check_job(result,78);
        t->callbacks++;
    });
    xpc_release(request);
    xpc_connection_send_barrier(x,^{
        CHECK(!t->callbacks && !t->cancels);
        t->barriers++;
    });
    xpc_connection_cancel(x);
    xpc_connection_cancel(x);
    CHECK(!xpc_connection_get_pid(x));
    xpc_release(x);
    dispatch_resume(q);
    mq_drain(q);
    CHECK(t->barriers==1 && t->cancels==1 && !t->callbacks && !t->finalized);
    dispatch_resume(replies);
    mq_drain(replies);
    CHECK(t->callbacks==2 && t->finalized==1);
    dispatch_release(q);
    dispatch_release(replies);
}
