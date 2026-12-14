// The client submits one request at a time to the replacement scale process.
// Each one has an independent reply port and a release fence on the same FIFO.
_Static_assert((int)PAGE==(int)data_page && (int)data_limit==(int)data_max,"wire bounds");
typedef struct {
    dispatch_queue_t q;
    Port reply;
    uint32_t provider,serial;
    size_t n;
    unsigned status,delivered;
    uintptr_t mapped;
} XDTrial;
static uint8_t xd_byte(unsigned serial,unsigned i) {
    return (uint8_t)(i*37+(i>>8)+serial*17);
}
static void xd_receive(XDTrial *t) {
    Packet packet;
    Envelope e;
    CHECK(!message(&packet.buf,0,t->reply));
    Header h=packet.buf.h;
    CHECK(h.id==RESPONSE_ID && !h.remote && !h.voucher && h.local==t->reply &&
          decode_dict(&packet,&e) && e.serial==t->serial);
    uint64_t pid,status;
    CHECK(get_number(&e.dict,"pid",&pid) && pid==t->provider && pid!=my_pid());
    CHECK(get_number(&e.dict,"status",&status) && status==t->status);
    if(status) {
        CHECK(e.dict.count==2 && !e.port);
        return;
    }
    uint64_t sum;
    CHECK(get_number(&e.dict,"sum",&sum));
    xpc_object_t value=xd_import(&e,t->n,t->q);
    CHECK(!e.port && xpc_data_get_length(value)==t->n);
    CHECK(sum==share_hash(xpc_data_get_bytes_ptr(value),t->n));
    const char *key="blob";
    xpc_object_t dict=xpc_dictionary_create(&key,&value,1);
    xpc_release(value);
    dispatch_async(&main_lane,^{
        CHECK(main_running && pthread_self()==initial && xpc_dictionary_get_count(dict)==1);
        size_t len;
        const uint8_t *p=xpc_dictionary_get_data(dict,"blob",&len);
        CHECK(len==t->n && (!len || p));
        for(unsigned i=0;i<len;i++) CHECK(p[i]==xd_byte(t->serial,i));
        if(len>data_inline) t->mapped=(uintptr_t)p;
        t->delivered++;
        xpc_release(dict);
    });
}

static void xd_round_trip(RpcClient *rpc,dispatch_queue_t q,unsigned serial,size_t n,unsigned status) {
    XDTrial trial={.q=q,.provider=rpc->provider,.serial=serial,.n=n,.status=status};
    XDTrial *t=&trial;
    t->reply=allocate_port();
    CHECK(t->reply);
    xpc_object_t dict=xpc_dictionary_create(NULL,NULL,0);
    CHECK(dict);
    uintptr_t original=0;
    if(n<=data_inline) {
        uint8_t small[data_inline];
        for(unsigned i=0;i<n;i++) small[i]=xd_byte(serial,i);
        xpc_dictionary_set_data(dict,"blob",small,n);
        if(n) small[0]^=255;
    } else {
        void *a,*b;
        size_t split=n-17;
        dispatch_data_t first=dispatch_data_create_alloc(split,&a);
        dispatch_data_t second=dispatch_data_create_alloc(n-split,&b);
        CHECK(first && second);
        original=(uintptr_t)a;
        for(unsigned i=0;i<split;i++) ((uint8_t *)a)[i]=xd_byte(serial,i);
        for(unsigned i=split;i<n;i++) ((uint8_t *)b)[i-split]=xd_byte(serial,i);
        dispatch_data_t joined=dispatch_data_create_concat(first,second);
        dispatch_release(first);
        dispatch_release(second);
        xpc_object_t value=xpc_data_create_with_dispatch_data(joined);
        dispatch_release(joined);
        xpc_dictionary_set_value(dict,"blob",value);
        xpc_release(value);
    }

    Dict wire;
    Port entry=xd_payload(dict,&wire);
    if(entry) CHECK(!xpc_dictionary_get_value(dict,"blob")->data->flat);
    // Send malformed metadata through the actual service, then reuse it.
    if(status==share_size || status==share_checksum) {
        reset_dict(&wire);
        CHECK(put_number(&wire,"n",status==share_size?data_max+1:n) &&
              put_number(&wire,"sum",0));
    }
    Packet p;
    Header offer={COPY_SEND|(MAKE_ONCE<<8),0,rpc->service,t->reply,0,data_offer};
    encode_dict(&p,offer,&wire,serial,status==share_shape?0:entry);
    CHECK(!message(&p.buf,SEND|QUEUE_CALL,0));
    xpc_release(dict);
    if(entry) CHECK(!drop_send(entry));
    if(original) released(original,data_span(n-17)/PAGE);

    reset_dict(&wire);
    encode_dict(&p,(Header){COPY_SEND,0,rpc->service,0,0,data_released},&wire,
                serial+(status==share_serial),0);
    CHECK(!message(&p.buf,SEND|QUEUE_CALL,0));
    dispatch_async(q,^{ xd_receive(t); });
    mq_drain(q);
    CHECK(!drop_receive(t->reply));
    if(!status) {
        CHECK(!t->delivered && loop_drain()==1 && t->delivered==1);
        mq_drain(q);
        if(n>data_inline) {
            CHECK(t->mapped);
            released(t->mapped,data_span(n)/PAGE);
        }
    } else CHECK(!t->delivered && !main_lane.items_head);
}

void run_xpc_data(RpcClient *rpc) {
    CHECK(rpc->generation==2 && rpc->client==my_pid());
    // Replacement, self-assignment and removal must respect borrowed getters.
    xpc_object_t dict=xpc_dictionary_create(NULL,NULL,0);
    xpc_dictionary_set_data(dict,"take","abc",3);
    xpc_object_t held=xpc_retain(xpc_dictionary_get_value(dict,"take"));
    xpc_dictionary_set_value(dict,"take",held);
    xpc_dictionary_set_data(dict,"keep","z",1);
    xpc_dictionary_set_data(dict,"take","new",3);
    xpc_dictionary_set_value(dict,"take",NULL);
    CHECK(xpc_dictionary_get_count(dict)==1 && !xpc_dictionary_get_value(dict,"take") &&
          equal_bytes(xpc_dictionary_get_data(dict,"keep",NULL),"z",1));
    xpc_release(dict);
    CHECK(xpc_data_get_length(held)==3 && equal_bytes(xpc_data_get_bytes_ptr(held),"abc",3));
    xpc_release(held);

    dispatch_queue_t q=dispatch_queue_create("data.reply",NULL);
    CHECK(q);
    xd_round_trip(rpc,q,10,0,share_ok);
    xd_round_trip(rpc,q,11,data_inline,share_ok);
    xd_round_trip(rpc,q,12,data_inline+1,share_ok);
    xd_round_trip(rpc,q,13,100,share_size);
    xd_round_trip(rpc,q,14,100,share_shape);
    xd_round_trip(rpc,q,15,100,share_checksum);
    xd_round_trip(rpc,q,16,100,share_serial);
    xd_round_trip(rpc,q,17,PAGE+13,share_ok);
    dispatch_release(q);
}
