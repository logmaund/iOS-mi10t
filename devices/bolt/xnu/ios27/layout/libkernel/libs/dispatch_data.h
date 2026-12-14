// Guest-only dispatch data subset. Metadata uses the early arena. Owned
// buffers have dedicated pages so no arena bytes enter a memory object.
#define DATA_API __attribute__((used,noinline))
enum { data_limit=64*PAGE, region_limit=64 };
typedef struct data_object *dispatch_data_t;
struct data_object {
    struct dispatch_object_s base;
    size_t size;
    unsigned count;
    const void *bytes;
    dispatch_data_t flat;
    dispatch_queue_t queue;
    dispatch_block_t destructor;
    dispatch_data_t leaves[];
};
struct data_object _dispatch_data_empty={.base={data_kind,UINT32_MAX}};
#define DATA_EMPTY (&_dispatch_data_empty)

static size_t data_span(size_t n) { return (n+PAGE-1)&~(size_t)(PAGE-1); }
static void *data_pages(size_t n) {
    long p=syscall6(197,0,data_span(n),3,0x1002,-1,0);
    return p>0?(void *)p:NULL;
}
static void data_unmap(const void *p,size_t n) {
    CHECK(!syscall6(73,(long)p,data_span(n),0,0,0,0));
}
static void data_seal(const void *p,size_t n) {
    CHECK(!syscall6(74,(long)p,data_span(n),1,0,0,0));
}
static void data_retain(void *p) {
    dispatch_data_t d=p;
    if(d==DATA_EMPTY) return;
    unsigned n=__atomic_fetch_add(&d->base.refs,1,__ATOMIC_RELAXED);
    CHECK(n && n<UINT32_MAX);
}
static void data_finish(void *p) {
    dispatch_block_t destroy=p;
    destroy();
    Block_release(destroy);
}
static void data_release(void *p) {
    dispatch_data_t d=p;
    if(d==DATA_EMPTY) return;
    unsigned n=__atomic_fetch_sub(&d->base.refs,1,__ATOMIC_ACQ_REL);
    CHECK(n);
    if(n!=1) return;
    for(unsigned i=0;i<d->count;i++) dispatch_release(d->leaves[i]);
    if(d->flat) dispatch_release(d->flat);
    if(d->destructor) {
        dispatch_async_f(d->queue,d->destructor,data_finish);
        if(d->queue->managed) dispatch_release(d->queue);
    } else if(d->bytes) data_unmap(d->bytes,d->size);
    mfm_free(d);
}
DATA_API size_t dispatch_data_get_size(dispatch_data_t d) { return d->size; }
DATA_API dispatch_data_t dispatch_data_create_alloc(size_t size,void **out) {
    if(out) *out=NULL;
    if(!size) return DATA_EMPTY;
    if(size>data_limit) return NULL;
    void *p=data_pages(size);
    if(!p) return NULL;
    dispatch_data_t d=_dispatch_object_alloc(data_kind,sizeof(*d));
    d->size=size;
    d->bytes=p;
    if(out) *out=p;
    return d;
}
DATA_API dispatch_data_t dispatch_data_create(const void *bytes,size_t size,
        dispatch_queue_t queue,dispatch_block_t destructor) {
    if(size>data_limit || (size && !bytes)) return NULL;
    if(destructor) {
        if(!queue) queue=parallel_q;
        if(!size) {
            dispatch_async(queue,destructor);
            return DATA_EMPTY;
        }
        dispatch_data_t d=_dispatch_object_alloc(data_kind,sizeof(*d));
        d->size=size;
        d->bytes=bytes;
        d->queue=queue;
        if(queue->managed) dispatch_retain(queue);
        d->destructor=Block_copy(destructor);
        return d;
    }
    void *p;
    dispatch_data_t d=dispatch_data_create_alloc(size,&p);
    if(d && size) {
        dict_copy(p,bytes,size);
        data_seal(p,size);
    }
    return d;
}
static unsigned data_regions(dispatch_data_t d) { return d->count?d->count:!!d->size; }
static dispatch_data_t data_leaf(dispatch_data_t d,unsigned i) { return d->count?d->leaves[i]:d; }
DATA_API dispatch_data_t dispatch_data_create_concat(dispatch_data_t a,dispatch_data_t b) {
    if(!a->size || !b->size) {
        dispatch_data_t single=a->size?a:b;
        dispatch_retain(single);
        return single;
    }
    unsigned na=data_regions(a),count=na+data_regions(b);
    if(count>region_limit || a->size>data_limit-b->size) return NULL;
    dispatch_data_t d=_dispatch_object_alloc(data_kind,sizeof(*d)+count*sizeof(dispatch_data_t));
    d->size=a->size+b->size;
    d->count=count;
    for(unsigned i=0;i<count;i++) {
        d->leaves[i]=i<na?data_leaf(a,i):data_leaf(b,i-na);
        dispatch_retain(d->leaves[i]);
    }
    return d;
}
typedef bool (*DataVisitor)(void *,dispatch_data_t,size_t,const void *,size_t);
typedef bool (^DataBlock)(dispatch_data_t,size_t,const void *,size_t);
DATA_API bool dispatch_data_apply_f(dispatch_data_t d,void *ctx,DataVisitor visit) {
    size_t offset=0;
    for(unsigned i=0;i<data_regions(d);i++) {
        dispatch_data_t r=data_leaf(d,i);
        if(!visit(ctx,r,offset,r->bytes,r->size)) return false;
        offset+=r->size;
    }
    return true;
}
static bool data_visit(void *ctx,dispatch_data_t r,size_t off,const void *p,size_t n) {
    return ((DataBlock)ctx)(r,off,p,n);
}
DATA_API bool dispatch_data_apply(dispatch_data_t d,DataBlock visit) {
    return dispatch_data_apply_f(d,visit,data_visit);
}
static bool data_copy(void *dest,dispatch_data_t r,size_t off,const void *p,size_t n) {
    dict_copy((uint8_t *)dest+off,p,n);
    return true;
}
DATA_API const void *dispatch_data_get_flattened_bytes_4libxpc(dispatch_data_t d) {
    if(!d->count) return d->bytes;
    dispatch_data_t cached=__atomic_load_n(&d->flat,__ATOMIC_ACQUIRE);
    if(cached) return cached->bytes;
    void *p;
    dispatch_data_t leaf=dispatch_data_create_alloc(d->size,&p);
    if(!leaf) return NULL;
    dispatch_data_apply_f(d,p,data_copy);
    data_seal(p,d->size);
    // Readers own references. Publish one complete mapping and free losers.
    if(__atomic_compare_exchange_n(&d->flat,&cached,leaf,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
        return p;
    dispatch_release(leaf);
    return cached->bytes;
}
DATA_API dispatch_data_t dispatch_data_create_map(dispatch_data_t d,const void **out,size_t *size) {
    const void *p=dispatch_data_get_flattened_bytes_4libxpc(d);
    if(out) *out=p;
    if(size) *size=p?d->size:0;
    if(!p && d->size) return NULL;
    if(d->count) d=__atomic_load_n(&d->flat,__ATOMIC_ACQUIRE);
    dispatch_retain(d);
    return d;
}

// Private wire layouts from this guest's generated mach_vm.h (4-byte MIG packing).
#pragma pack(push,4)
typedef struct {
    Header h; Right parent; uint8_t ndr[8];
    uint64_t size,address; uint32_t protection;
} DataEntryRequest;
typedef struct { Header h; Right entry; uint8_t ndr[8]; uint64_t size; } DataEntryReply;
#pragma pack(pop)
_Static_assert(sizeof(DataEntryRequest)==68 && sizeof(DataEntryReply)==56,"entry RPC");
DATA_API Port dispatch_data_make_memory_entry(dispatch_data_t d) {
    if(!d->size) return 0;
    // Always snapshot. A borrowed, unaligned leaf may have unrelated neighbours.
    void *p=data_pages(d->size);
    if(!p) return 0;
    dispatch_data_apply_f(d,p,data_copy);
    size_t span=data_span(d->size);
    data_seal(p,span);
    Port reply=reply_port(),entry=0;
    if(reply) {
        union { Buffer b; DataEntryRequest req; DataEntryReply res; } u;
        u.req=(DataEntryRequest){
            .h={COMPLEX|COPY_SEND|(MAKE_ONCE<<8),sizeof(u.req),self_task(),reply,0,4817},
            .parent=transfer(0,COPY_SEND),.ndr={[4]=1},.size=span,.address=(uintptr_t)p,.protection=1
        };
        if(!message(&u.b,SEND|KOBJECT_CALL,reply) && u.b.h.id==4917 &&
           u.b.h.local==reply && !u.b.h.remote && (u.b.h.bits&COMPLEX) &&
           u.b.h.size==sizeof(u.res) && valid_right(u.res.entry)) {
            if(u.res.size==span) entry=u.res.entry.name;
            else CHECK(!drop_send(u.res.entry.name));
        }
        CHECK(!drop_receive(reply));
    }
    data_unmap(p,span);
    return entry;
}

typedef const struct data_format { unsigned tag; } *dispatch_data_format_type_t;
const struct data_format _dispatch_data_format_type_none={0},_dispatch_data_format_type_base64={1};
#define DATA_RAW (&_dispatch_data_format_type_none)
#define DATA_BASE64 (&_dispatch_data_format_type_base64)
static const char data_digits[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static unsigned data_digit(unsigned c) {
    for(unsigned i=0;i<64;i++) if(c==data_digits[i]) return i;
    return 64;
}
// Strict canonical Base64. Reject bad padding, unused bits and other formats.
DATA_API dispatch_data_t dispatch_data_create_with_transform(dispatch_data_t d,
        dispatch_data_format_type_t from,dispatch_data_format_type_t to) {
    bool encode=from==DATA_RAW && to==DATA_BASE64;
    if(!encode && !(from==DATA_BASE64 && to==DATA_RAW)) return NULL;
    size_t n=d->size;
    if(!n) return DATA_EMPTY;
    const uint8_t *src=dispatch_data_get_flattened_bytes_4libxpc(d);
    if(!src || (!encode && n%4)) return NULL;
    unsigned pad=encode?0:(src[n-1]=='=')+(src[n-2]=='=');
    size_t count=encode?(n+2)/3*4:n/4*3-pad;
    void *p;
    dispatch_data_t out=dispatch_data_create_alloc(count,&p);
    if(!out) return NULL;
    uint8_t *dst=p;
    unsigned rem=0,bits=0;
    size_t j=0;
    for(size_t i=0;i<n-pad;i++) {
        unsigned v=encode?src[i]:data_digit(src[i]);
        if(!encode && v==64) goto invalid;
        unsigned in=encode?8:6,width=encode?6:8;
        rem=(rem<<in)|v;
        bits+=in;
        while(bits>=width) {
            bits-=width;
            unsigned code=rem>>bits;
            dst[j++]=encode?data_digits[code&63]:code;
        }
    }
    if(encode) {
        if(bits) dst[j++]=data_digits[(rem<<(6-bits))&63];
        while(j<count) dst[j++]='=';
    } else if((rem&((1u<<bits)-1)) || j!=count ||
              (pad && src[n-1]!='=')) goto invalid;
    data_seal(p,count);
    return out;
invalid:
    dispatch_release(out);
    return NULL;
}

// One bounded read on a worker for regular files and ready descriptors.
// Keep the descriptor open until delivery. The callback borrows the data.
typedef void (^DataHandler)(dispatch_data_t,int);
DATA_API void dispatch_read(int fd,size_t length,dispatch_queue_t q,DataHandler handler) {
    if(q->managed) dispatch_retain(q);
    dispatch_async(serial_q,^{
        size_t n=length==SIZE_MAX?data_limit:length;
        void *p;
        dispatch_data_t d=dispatch_data_create_alloc(n,&p);
        long rc=d?syscall6(SYS_read,fd,(long)p,n,0,0,0):-ENOMEM;
        if(rc<=0) {
            if(d) dispatch_release(d);
            d=DATA_EMPTY;
        } else {
            CHECK((size_t)rc<=n);
            size_t used=data_span(rc);
            if(used<data_span(n)) data_unmap((uint8_t *)p+used,data_span(n)-used);
            d->size=rc;
            data_seal(p,used);
        }
        dispatch_async(q,^{
            handler(d,rc<0?-rc:0);
            dispatch_release(d);
        });
        if(q->managed) dispatch_release(q);
    });
}
#undef DATA_API
