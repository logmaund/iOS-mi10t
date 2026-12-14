#include "../../endpoint_wire.h"
// Process-local type identities. The private wire carries tags, never
// descriptor addresses or a dictionary's reply context.
typedef const struct XOType { unsigned kind; } *xpc_type_t;
#ifdef LAB_TRANSFER
#define XT_TYPES(X) X(error,XV_ERROR) X(fd,XV_FD)
#else
#define XT_TYPES(X)
#endif
#define XO_TYPES(X) XT_TYPES(X) \
    X(dictionary,XV_DICT) X(array,XV_ARRAY) X(string,XV_STRING) \
    X(int64,XV_INT) X(uint64,XV_UINT) X(double,XV_DOUBLE) X(bool,XV_BOOL) \
    X(data,XV_DATA) X(connection,XV_CONN) X(date,XV_DATE) X(uuid,XV_UUID) \
    X(endpoint,XV_ENDPOINT) X(null,XV_NULL)
#define XO_DEFINE(name,tag) const struct XOType _xpc_type_##name={tag};
XO_TYPES(XO_DEFINE)
#undef XO_DEFINE

// This freestanding interpreter starts before relocation. Keep Clang from
// folding the switch into a table of absolute descriptor addresses.
XV_API __attribute__((optnone)) xpc_type_t xpc_get_type(xpc_object_t x) {
    if(!x) return NULL;
#define XO_CASE(name,tag) case tag: return &_xpc_type_##name;
    switch(x->kind) { XO_TYPES(XO_CASE) }
#undef XO_CASE
    return NULL;
}
#undef XO_TYPES
#undef XT_TYPES
#ifdef LAB_TRANSFER
#include "xpc_transfer.h"
#endif

// Copy the graph itself, independent of the smaller message byte limit.
// In particular a copy of a received dictionary cannot consume its reply.
static xpc_object_t xo_copy(xpc_object_t x,unsigned depth) {
    if(!x || depth>xv_depth) return NULL;
    switch(x->kind) {
        case XV_DICT: case XV_ARRAY: {
            bool dict=x->kind==XV_DICT;
            xpc_object_t y=dict?xpc_dictionary_create(NULL,NULL,0):xpc_array_create_empty();
            for(unsigned i=0;i<x->count;i++) {
                xpc_object_t child=xo_copy(x->slots[i].value,depth+1);
                if(!child) { xpc_release(y); return NULL; }
                if(dict) xpc_dictionary_set_value(y,x->slots[i].key,child);
                else xpc_array_append_value(y,child);
                xpc_release(child);
            }
            return y;
        }
        case XV_STRING: return xpc_string_create(x->text);
        case XV_INT: return xpc_int64_create(x->signed_value);
        case XV_UINT: return xpc_uint64_create(x->bits);
        case XV_DOUBLE: return xpc_double_create(x->real);
        case XV_BOOL: return xpc_bool_create(x->bits);
        case XV_DATE: return xpc_date_create(x->signed_value);
        case XV_UUID: return xpc_uuid_create(x->uuid);
        case XV_NULL: return xpc_null_create();
        case XV_DATA: return xpc_data_create(xpc_data_get_bytes_ptr(x),xpc_data_get_length(x));
#ifdef LAB_TRANSFER
        case XV_FD: case XV_ERROR:
#endif
        case XV_ENDPOINT: return xpc_retain(x);
        default: return NULL;
    }
}
XV_API xpc_object_t xpc_copy(xpc_object_t x) { return xo_copy(x,1); }
static bool xo_equal(xpc_object_t x,xpc_object_t y,unsigned depth) {
    if(!x || !y || x->kind!=y->kind || depth>xv_depth) return false;
    if(x==y) return true;
    switch(x->kind) {
        case XV_DICT: case XV_ARRAY:
            if(x->count!=y->count) return false;
            for(unsigned i=0;i<x->count;i++) {
                xpc_object_t other=x->kind==XV_DICT?
                    xpc_dictionary_get_value(y,x->slots[i].key):y->slots[i].value;
                if(!xo_equal(x->slots[i].value,other,depth+1)) return false;
            }
            return true;
        case XV_STRING: {
            size_t n=xpc_string_get_length(x);
            return n==xpc_string_get_length(y) && equal_bytes(x->text,y->text,n);
        }
        case XV_DATA: {
            size_t n=xpc_data_get_length(x);
            if(n!=xpc_data_get_length(y)) return false;
            const void *a=xpc_data_get_bytes_ptr(x),*b=xpc_data_get_bytes_ptr(y);
            return !n || (a && b && equal_bytes(a,b,n));
        }
        case XV_UUID: return equal_bytes(x->uuid,y->uuid,16);
        case XV_NULL: return true;
        case XV_DOUBLE: return x->real==y->real;
        case XV_DATE: case XV_INT: return x->signed_value==y->signed_value;
        case XV_BOOL: case XV_UINT: return x->bits==y->bits;
        case XV_ENDPOINT: return x->endpoint==y->endpoint;
        default: return false;
    }
}
XV_API bool xpc_equal(xpc_object_t x,xpc_object_t y) { return xo_equal(x,y,1); }

static XOContext *xo_context(xpc_connection_t peer,Port right,unsigned serial,bool outgoing) {
    XOContext *route=mfm_alloc(sizeof(*route));
    CHECK(route);
    *route=(XOContext){.peer=xpc_retain(peer),.right=right,.serial=serial,.outgoing=outgoing};
    return route;
}
XV_API xpc_connection_t xpc_dictionary_get_remote_connection(xpc_object_t x) {
    return x && x->kind==XV_DICT && x->route?x->route->peer:NULL;
}
XV_API xpc_object_t xpc_dictionary_create_reply(xpc_object_t original) {
    xpc_connection_t peer=xpc_dictionary_get_remote_connection(original);
    if(!peer || original->route->outgoing) return NULL;
#ifdef LAB_TRANSFER
    uintptr_t owner=__atomic_load_n(&original->route->owner,__ATOMIC_ACQUIRE);
    if((owner && owner!=(uintptr_t)pthread_self()) ||
       !__atomic_compare_exchange_n(&original->route->owner,&owner,2,false,
                                    __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) return NULL;
#endif
    Port right=__atomic_exchange_n(&original->route->right,0,__ATOMIC_ACQ_REL);
    if(!right) return NULL;
    xpc_object_t reply=xpc_dictionary_create(NULL,NULL,0);
    reply->route=xo_context(peer,right,original->route->serial,true);
    return reply;
}

// A failed validation must leave the one-shot right with the caller.
// On successful submission only the queue owns it, even if the caller
// immediately releases the reply dictionary.
static bool xo_send_reply(xpc_connection_t peer,xpc_object_t response) {
    XOContext *r=response->route;
    if(!r || !r->outgoing || r->peer!=peer) return false;
    XVWire w;
    Dict d;
    reset_dict(&d);
#ifdef LAB_TRANSFER
    xpc_object_t file=xpc_dictionary_get_value(response,"file");
    if(file && file->kind==XV_FD) return xt_send_file(r,response,file);
#endif
    if(!xv_pack(&w,response) || !put_data(&d,"tree",w.bytes,w.len)) return false;
    Port right=__atomic_exchange_n(&r->right,0,__ATOMIC_ACQ_REL);
    if(!right) return false;
    Packet *packet=mfm_alloc(sizeof(*packet));
    CHECK(packet);
    encode_dict(packet,(Header){ONCE,0,right,0,0,xo_response},&d,r->serial,0);
    XVConnection *c=peer->connection;
    dispatch_async(c->queue,^{
        CHECK(!message(&packet->buf,SEND|QUEUE_CALL,0));
        mfm_free(packet);
    });
    return true;
}
