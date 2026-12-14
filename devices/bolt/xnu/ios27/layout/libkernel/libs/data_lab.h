// Exercise the guest entry after its source and scratch mapping are both gone.
#pragma pack(push,4)
typedef struct {
    Header h; Right entry; uint8_t ndr[8];
    uint64_t hint,size,mask; uint32_t flags; uint64_t offset;
    uint32_t copy,current,maximum,inherit;
} DataMapRequest;
typedef struct { Header h; Scalar status; uint64_t address; } DataMapReply;
#pragma pack(pop)
_Static_assert(sizeof(DataMapRequest)==100 && sizeof(DataMapReply)==44,"map RPC");
static void data_alias(void) {
    size_t n=PAGE+13;
    void *buf;
    dispatch_data_t d=dispatch_data_create_alloc(n,&buf);
    CHECK(d && buf);
    for(unsigned i=0;i<n;i++) ((uint8_t *)buf)[i]=(uint8_t)(i*13+17);
    Port entry=dispatch_data_make_memory_entry(d);
    CHECK(entry);
    ((uint8_t *)buf)[PAGE]=0;
    dispatch_release(d);
    released((uintptr_t)buf,2);
    Port reply=reply_port();
    CHECK(reply);
    union { Buffer b; DataMapRequest req; DataMapReply res; } u;
    u.req=(DataMapRequest){
        .h={COMPLEX|COPY_SEND|(MAKE_ONCE<<8),sizeof(u.req),self_task(),reply,0,4811},
        .entry=transfer(entry,COPY_SEND),.ndr={[4]=1},.size=data_span(n),.flags=1,
        .current=1,.maximum=1,.inherit=2
    };
    CHECK(!message(&u.b,SEND|KOBJECT_CALL,reply));
    CHECK(u.b.h.id==4911 && u.b.h.local==reply && !u.b.h.remote && !(u.b.h.bits&COMPLEX));
    CHECK(!u.res.status.value && u.b.h.size==sizeof(u.res) && u.res.address);
    CHECK(!drop_receive(reply) && !drop_send(entry));
    const uint8_t *p=(void *)u.res.address;
    for(unsigned i=0;i<data_span(n);i++) CHECK(p[i]==(i<n?(uint8_t)(i*13+17):0));
    CHECK(syscall6(74,(long)p,data_span(n),3,0,0,0)<0);
    data_unmap(p,n);
    released((uintptr_t)p,2);
}
typedef struct {
    unsigned visits,destroyed,ready[2],callbacks,delivered,fallback;
    dispatch_data_t maps[2],readback;
    const void *bytes[2];
    LabThread *threads[2];
} DataTrial;
static bool data_region(void *ctx,dispatch_data_t leaf,size_t off,const void *p,size_t n) {
    DataTrial *t=ctx;
    CHECK(off==2*t->visits && n==2 && dispatch_data_get_size(leaf)==n &&
          off+n<=6 && equal_bytes(p,&"abcdef"[off],n));
    t->visits++;
    return true;
}
static void data_reader(DataTrial *t,dispatch_data_t d,dispatch_queue_t q,unsigned i) {
    dispatch_retain(d);
    dispatch_async(q,^{
        size_t n;
        t->threads[i]=pthread_self();
        publish(t->ready+i,1);
        CHECK(await_phase(t->ready+(1-i),1));
        t->maps[i]=dispatch_data_create_map(d,t->bytes+i,&n);
        CHECK(t->maps[i] && !t->maps[i]->count && n==6 && equal_bytes(t->bytes[i],"abcdef",6));
        dispatch_release(d);
    });
}
static void data_codec(dispatch_data_t d,const char *plain,const char *encoded,size_t len) {
    dispatch_data_t b=dispatch_data_create_with_transform(d,DATA_RAW,DATA_BASE64);
    CHECK(b && b->size==len && equal_bytes(b->bytes,encoded,len));
    dispatch_data_t a=dispatch_data_create_with_transform(b,DATA_BASE64,DATA_RAW);
    CHECK(a && a->size==d->size && equal_bytes(a->bytes,plain,d->size));
    dispatch_release(b);
    dispatch_release(a);
}
static void data_reads(DataTrial *t,dispatch_queue_t q) {
    long fd=syscall6(SYS_open,(long)"/sbin/launchd",0,0,0,0,0);
    CHECK(fd>=0);
    dispatch_suspend(q);
    dispatch_read(fd,SIZE_MAX,q,^(dispatch_data_t d,int err){
        CHECK(!err && pthread_self()!=initial && !t->callbacks && d->size>4 && d->size<data_limit);
        dispatch_retain(d);
        dispatch_async(&main_lane,^{
            CHECK(pthread_self()==initial && t->callbacks==3 && !t->delivered);
            t->readback=d;
            t->delivered++;
        });
        t->callbacks++;
    });
    dispatch_read(fd,16,q,^(dispatch_data_t d,int err){
        CHECK(!err && t->callbacks==1 && d==DATA_EMPTY);
        t->callbacks++;
    });
    dispatch_read(-1,4,q,^(dispatch_data_t d,int err){
        CHECK(err==EBADF && t->callbacks==2 && d==DATA_EMPTY);
        t->callbacks++;
    });
    // Ensure the I/O worker finished even with delivery suspended.
    lock();
    while(serial_q->active || serial_q->items_head) wait_for(&changed);
    CHECK(!t->callbacks && q->items_head);
    unlock();
    CHECK(!syscall6(SYS_close,fd,0,0,0,0,0));
    dispatch_resume(q);
    mq_drain(q);
    CHECK(t->callbacks==3 && !t->delivered && loop_drain()==1 && t->delivered==1);
    CHECK(equal_bytes(t->readback->bytes,"\xcf\xfa\xed\xfe",4));
    dispatch_release(t->readback);
}
void run_dispatch_data(void) {
    DataTrial trial={0},*t=&trial;
    dispatch_queue_t a=dispatch_queue_create("data.a",NULL),b=dispatch_queue_create("data.b",NULL);
    CHECK(a && b && a!=b);
    char source[]="ab";
    dispatch_data_t x=dispatch_data_create(source,2,NULL,NULL);
    source[0]='X';
    dispatch_data_t y=dispatch_data_create("cd",2,b,^{
        CHECK(pthread_self()!=initial && !t->destroyed);
        t->destroyed++;
    });
    void *buf;
    dispatch_data_t z=dispatch_data_create_alloc(2,&buf);
    CHECK(x && y && z && buf);
    dict_copy(buf,"ef",2);
    dispatch_data_t empty=dispatch_data_create(NULL,0,NULL,NULL);
    CHECK(empty==DATA_EMPTY && !dispatch_data_make_memory_entry(empty));
    CHECK(!dispatch_data_create_alloc(SIZE_MAX,&buf) && !buf);
    dispatch_data_t ab=dispatch_data_create_concat(x,y);
    dispatch_data_t all=dispatch_data_create_concat(ab,z);
    CHECK(all && dispatch_data_get_size(all)==6);
    CHECK(dispatch_data_create_concat(empty,x)==x);
    dispatch_release(x);
    dispatch_release(x);
    dispatch_release(y);
    dispatch_release(z);
    dispatch_release(ab);
    CHECK(!dispatch_data_apply(all,^bool(dispatch_data_t r,size_t off,const void *p,size_t n){
        data_region(t,r,off,p,n);
        return off==0;
    }) && t->visits==2);
    t->visits=0;
    CHECK(dispatch_data_apply_f(all,t,data_region) && t->visits==3 && !all->flat);
    data_reader(t,all,a,0);
    data_reader(t,all,b,1);
    mq_drain(a);
    mq_drain(b);
    CHECK(t->threads[0]!=t->threads[1] && t->bytes[0]==t->bytes[1] && !t->destroyed);
    dispatch_suspend(b);
    dispatch_release(all);
    CHECK(!t->destroyed);
    dispatch_resume(b);
    mq_drain(b);
    CHECK(t->destroyed==1);
    dispatch_release(t->maps[0]);
    data_codec(t->maps[1],"abcdef","YWJjZGVm",8);
    dispatch_release(t->maps[1]);
    released((uintptr_t)t->bytes[0],1);
    for(unsigned n=1;n<=2;n++) {
        x=dispatch_data_create("ab",n,NULL,NULL);
        data_codec(x,"ab",n==1?"YQ==":"YWI=",4);
        dispatch_release(x);
    }
    x=dispatch_data_create("YR==",4,NULL,NULL);
    CHECK(!dispatch_data_create_with_transform(x,DATA_BASE64,DATA_RAW));
    dispatch_release(x);
    x=dispatch_data_create("a",1,NULL,^{ publish(&t->fallback,1); });
    dispatch_release(x);
    CHECK(await_phase(&t->fallback,1));
    lock();
    while(parallel_q->active || parallel_q->items_head) wait_for(&changed);
    unlock();
    data_alias();
    data_reads(t,a);
    dispatch_release(a);
    dispatch_release(b);
}
