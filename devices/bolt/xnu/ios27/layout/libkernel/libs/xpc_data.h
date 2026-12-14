// Project XPC subset for the project interpreter. Dictionaries are
// single-writer and retain each value. Getters borrow from the owner.
#include "../../data_wire.h"
#include "../../value_wire.h"
#define XD_API __attribute__((used,noinline))
typedef struct XDObject *xpc_object_t;
typedef struct {
    char key[17];
    xpc_object_t value;
} XDSlot;
#ifdef LAB_OBJECTS
typedef struct {
    xpc_object_t peer;
    Port right;
    unsigned serial;
    bool outgoing;
#ifdef LAB_TRANSFER
    // 0 available, 1 reserved for the queue, 2 consumed, otherwise worker identity.
    uintptr_t owner;
#endif
} XOContext;
#define XO_INIT(x) ((x)->route=NULL)
#else
#define XO_INIT(x) ((void)0)
#endif
struct XDObject {
    unsigned refs,count,kind;
    dispatch_data_t data;
#ifdef LAB_VALUES
#ifdef LAB_ENDPOINTS
    union { uint8_t uuid[16]; Port endpoint; uint64_t bits; int64_t signed_value;
            double real; char *text; void *connection; };
#else
    union { uint64_t bits; int64_t signed_value; double real; char *text; void *connection; };
#endif
#endif
#ifdef LAB_OBJECTS
    XOContext *route;
#endif
    XDSlot slots[];
};

#ifdef LAB_VALUES
static void xv_close(xpc_object_t);
static bool xv_insertable(xpc_object_t,xpc_object_t);
#endif
XD_API xpc_object_t xpc_retain(xpc_object_t x) {
#ifdef LAB_TRANSFER
    if(x->kind==XV_ERROR) return x;
#endif
    unsigned n=__atomic_fetch_add(&x->refs,1,__ATOMIC_RELAXED);
    CHECK(n && n!=UINT32_MAX);
    return x;
}
XD_API void xpc_release(xpc_object_t x) {
#ifdef LAB_TRANSFER
    if(x->kind==XV_ERROR) return;
#endif
    unsigned n=__atomic_fetch_sub(&x->refs,1,__ATOMIC_ACQ_REL);
    CHECK(n);
    if(n!=1) return;
#ifdef LAB_OBJECTS
    if(x->route) {
        if(x->route->right) CHECK(!drop_send(x->route->right));
        xpc_release(x->route->peer);
        mfm_free(x->route);
    }
#endif
#ifdef LAB_VALUES
    if(x->kind==XV_CONN) xv_close(x);
#ifdef LAB_ENDPOINTS
#ifdef LAB_TRANSFER
    else if(x->kind==XV_FD) CHECK(!drop_send(x->endpoint));
#endif
    else if(x->kind==XV_ENDPOINT) CHECK(!drop_send(x->endpoint));
#endif
    else if(x->kind==XV_STRING) mfm_free(x->text);
    else
#endif
    if(x->kind==XV_DATA) dispatch_release(x->data);
    else for(unsigned i=0;i<x->count;i++) xpc_release(x->slots[i].value);
    mfm_free(x);
}
XD_API xpc_object_t xpc_data_create_with_dispatch_data(dispatch_data_t d) {
    if(!d) return NULL;
    xpc_object_t x=mfm_alloc(sizeof(*x));
    CHECK(x);
    XO_INIT(x);
    x->refs=1;
    x->kind=XV_DATA;
    x->count=0;
    dispatch_retain(d);
    x->data=d;
    return x;
}
XD_API xpc_object_t xpc_data_create(const void *bytes,size_t length) {
    dispatch_data_t d=dispatch_data_create(bytes,length,NULL,NULL);
    if(!d) return NULL;
    xpc_object_t x=xpc_data_create_with_dispatch_data(d);
    dispatch_release(d);
    return x;
}
XD_API size_t xpc_data_get_length(xpc_object_t x) {
    return x && x->kind==XV_DATA?dispatch_data_get_size(x->data):0;
}
XD_API const void *xpc_data_get_bytes_ptr(xpc_object_t x) {
    return x && x->kind==XV_DATA?dispatch_data_get_flattened_bytes_4libxpc(x->data):NULL;
}
static unsigned xd_find(xpc_object_t dict,const char *key,unsigned n) {
    for(unsigned i=0;i<dict->count;i++) {
        const char *s=dict->slots[i].key;
        if(chars(s)==n && equal_bytes(s,key,n)) return i;
    }
    return dict->count;
}
XD_API void xpc_dictionary_set_value(xpc_object_t dict,const char *key,xpc_object_t value) {
    CHECK(dict && dict->kind==XV_DICT && key);
#ifdef LAB_VALUES
    CHECK(!value || xv_insertable(dict,value));
#endif
    unsigned n=chars(key);
    CHECK(n && n<=16 && xv_utf8((const uint8_t *)key,n));
    unsigned i=xd_find(dict,key,n);
    if(i==dict->count) {
        if(!value) return;
        CHECK(i<MAX_KEYS);
        dict_copy(dict->slots[i].key,key,n+1);
        dict->slots[i].value=xpc_retain(value);
        dict->count++;
    } else {
        xpc_object_t previous=dict->slots[i].value;
        if(value) dict->slots[i].value=xpc_retain(value);
        else {
            unsigned last=--dict->count;
            if(i!=last) dict->slots[i]=dict->slots[last];
            dict->slots[last].value=NULL;
        }
        xpc_release(previous);
    }
}
XD_API xpc_object_t xpc_dictionary_create(const char *const *keys,const xpc_object_t *values,size_t n) {
    if(n>MAX_KEYS || (n && (!keys || !values))) return NULL;
    xpc_object_t x=mfm_alloc(sizeof(*x)+MAX_KEYS*sizeof(XDSlot));
    CHECK(x);
    XO_INIT(x);
    x->refs=1;
    x->count=0;
    x->kind=XV_DICT;
    x->data=NULL;
    for(size_t i=0;i<n;i++) xpc_dictionary_set_value(x,keys[i],values[i]);
    return x;
}
XD_API size_t xpc_dictionary_get_count(xpc_object_t x) {
    return x && x->kind==XV_DICT?x->count:0;
}
XD_API xpc_object_t xpc_dictionary_get_value(xpc_object_t x,const char *key) {
    if(!x || x->kind!=XV_DICT || !key) return NULL;
    unsigned i=xd_find(x,key,chars(key));
    return i<x->count?x->slots[i].value:NULL;
}
XD_API void xpc_dictionary_set_data(xpc_object_t x,const char *key,const void *bytes,size_t n) {
    xpc_object_t v=xpc_data_create(bytes,n);
    CHECK(v);
    xpc_dictionary_set_value(x,key,v);
    xpc_release(v);
}
XD_API const void *xpc_dictionary_get_data(xpc_object_t x,const char *key,size_t *length) {
    xpc_object_t v=xpc_dictionary_get_value(x,key);
    if(length) *length=xpc_data_get_length(v);
    return xpc_data_get_bytes_ptr(v);
}
#undef XD_API

// Serialize the "blob" value. Small payloads fit the dictionary frame.
// Large payloads use one isolated memory entry, even for composite data.
static bool xd_hash_leaf(void *ctx,dispatch_data_t leaf,size_t off,const void *p,size_t n) {
    uint64_t *sum=ctx;
    *sum=share_update(*sum,p,n);
    return true;
}
static Port xd_payload(xpc_object_t dict,Dict *wire) {
    xpc_object_t value=xpc_dictionary_get_value(dict,"blob");
    CHECK(value && value->data);
    size_t n=xpc_data_get_length(value);
    uint64_t sum=share_hash(NULL,0);
    CHECK(dispatch_data_apply_f(value->data,&sum,xd_hash_leaf));
    reset_dict(wire);
    CHECK(put_number(wire,"n",n) && put_number(wire,"sum",sum));
    if(n<=data_inline) {
        CHECK(put_data(wire,"blob",xpc_data_get_bytes_ptr(value),n));
        return 0;
    }
    Port entry=dispatch_data_make_memory_entry(value->data);
    CHECK(entry);
    return entry;
}

// Consume the returned right. The last XPC owner schedules the unmap.
static xpc_object_t xd_import(Envelope *reply,size_t n,dispatch_queue_t cleanup) {
    xpc_object_t value;
    if(n<=data_inline) {
        Slice blob;
        CHECK(!reply->port && reply->dict.count==4 && get_field(&reply->dict,"blob",DATA,&blob) &&
              blob.len==n);
        value=xpc_data_create(blob.data,n);
    } else {
        CHECK(n<=data_max && reply->port && reply->dict.count==3);
        const uint8_t *p=data_map_entry(reply->port,data_span(n));
        CHECK(p && !drop_send(reply->port));
        reply->port=0;
        CHECK(syscall6(74,(long)p,data_span(n),3,0,0,0)<0);
        dispatch_data_t d=dispatch_data_create(p,n,cleanup,^{
            CHECK(pthread_self()!=initial);
            data_unmap(p,n);
        });
        value=xpc_data_create_with_dispatch_data(d);
        dispatch_release(d);
    }
    CHECK(value);
    return value;
}
