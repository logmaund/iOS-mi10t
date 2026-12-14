// One writer per container. References may cross queues. Bound traversal
// before retaining a child, including the case of an indirect cycle.
#define XV_API __attribute__((used,noinline))
static xpc_object_t xv_new(unsigned kind) {
    size_t size=sizeof(struct XDObject)+(kind==XV_ARRAY?MAX_KEYS*sizeof(XDSlot):0);
    xpc_object_t x=mfm_alloc(size);
    CHECK(x);
    XO_INIT(x);
    x->refs=1;
    x->kind=kind;
    x->count=0;
    x->data=NULL;
    return x;
}
static bool xv_visit(xpc_object_t parent,xpc_object_t x,unsigned depth,unsigned *budget) {
#ifdef LAB_TRANSFER
    if(x->kind==XV_ERROR) return false;
#endif
    if(parent==x || x->kind==XV_CONN || x->kind==XV_ENDPOINT || depth>xv_depth || !*budget) return false;
    --*budget;
    for(unsigned i=0;i<x->count;i++)
        if(!xv_visit(parent,x->slots[i].value,depth+1,budget)) return false;
    return true;
}
static bool xv_insertable(xpc_object_t parent,xpc_object_t child) {
    unsigned budget=xv_nodes-1;
    return xv_visit(parent,child,2,&budget);
}
static void xv_put(xpc_object_t d,const char *key,xpc_object_t value) {
    CHECK(value);
    xpc_dictionary_set_value(d,key,value);
    xpc_release(value);
}
#define XV_NUMBER(name,type,tag,field) \
XV_API xpc_object_t xpc_##name##_create(type value) { \
    xpc_object_t x=xv_new(tag); x->field=value; return x; \
} \
XV_API type xpc_##name##_get_value(xpc_object_t x) { \
    return x && x->kind==tag?x->field:0; \
} \
XV_API type xpc_dictionary_get_##name(xpc_object_t d,const char *key) { \
    return xpc_##name##_get_value(xpc_dictionary_get_value(d,key)); \
}
XV_NUMBER(int64,int64_t,XV_INT,signed_value)
XV_NUMBER(uint64,uint64_t,XV_UINT,bits)
XV_NUMBER(double,double,XV_DOUBLE,real)
XV_NUMBER(bool,bool,XV_BOOL,bits)
#undef XV_NUMBER
#define XV_SET(name,type) \
XV_API void xpc_dictionary_set_##name(xpc_object_t d,const char *key,type value) { \
    xv_put(d,key,xpc_##name##_create(value)); \
}
XV_SET(int64,int64_t)
XV_SET(uint64,uint64_t)
XV_SET(bool,bool)
#undef XV_SET

#ifdef LAB_ENDPOINTS
XV_API xpc_object_t xpc_date_create(int64_t nanoseconds) {
    xpc_object_t x=xv_new(XV_DATE);
    x->signed_value=nanoseconds;
    return x;
}
XV_API int64_t xpc_date_get_value(xpc_object_t x) {
    return x && x->kind==XV_DATE?x->signed_value:0;
}
XV_API xpc_object_t xpc_uuid_create(const uint8_t bytes[16]) {
    xpc_object_t x=xv_new(XV_UUID);
    dict_copy(x->uuid,bytes,16);
    return x;
}
XV_API const uint8_t *xpc_uuid_get_bytes(xpc_object_t x) {
    return x && x->kind==XV_UUID?x->uuid:NULL;
}
#endif
static xpc_object_t xv_text(const uint8_t *s,unsigned n) {
    if(n>xv_bytes || !xv_utf8(s,n)) return NULL;
    xpc_object_t x=xv_new(XV_STRING);
    x->text=mfm_alloc(n+1);
    CHECK(x->text);
    dict_copy(x->text,s,n);
    x->text[n]=0;
    return x;
}
XV_API xpc_object_t xpc_string_create(const char *s) {
    return s?xv_text((const uint8_t *)s,chars(s)):NULL;
}
XV_API const char *xpc_string_get_string_ptr(xpc_object_t x) {
    return x && x->kind==XV_STRING?x->text:NULL;
}
XV_API size_t xpc_string_get_length(xpc_object_t x) {
    const char *s=xpc_string_get_string_ptr(x);
    return s?chars(s):0;
}
XV_API void xpc_dictionary_set_string(xpc_object_t d,const char *key,const char *s) {
    xv_put(d,key,xpc_string_create(s));
}
XV_API const char *xpc_dictionary_get_string(xpc_object_t d,const char *key) {
    return xpc_string_get_string_ptr(xpc_dictionary_get_value(d,key));
}
XV_API bool xpc_dictionary_apply(xpc_object_t d,bool (^visit)(const char *,xpc_object_t)) {
    if(!d || d->kind!=XV_DICT) return false;
    for(unsigned i=0;i<d->count;i++)
        if(!visit(d->slots[i].key,d->slots[i].value)) return false;
    return true;
}
XV_API xpc_object_t xpc_dictionary_get_array(xpc_object_t d,const char *key) {
    xpc_object_t x=xpc_dictionary_get_value(d,key);
    return x && x->kind==XV_ARRAY?x:NULL;
}
XV_API void xpc_array_set_value(xpc_object_t a,size_t i,xpc_object_t value) {
    CHECK(a && a->kind==XV_ARRAY && value && xv_insertable(a,value));
    xpc_object_t old=NULL;
    if(i==SIZE_MAX) {
        CHECK(a->count<MAX_KEYS);
        i=a->count++;
    } else {
        CHECK(i<a->count);
        old=a->slots[i].value;
    }
    a->slots[i].value=xpc_retain(value);
    if(old) xpc_release(old);
}
XV_API void xpc_array_append_value(xpc_object_t a,xpc_object_t v) {
    xpc_array_set_value(a,SIZE_MAX,v);
}
XV_API void xpc_array_set_uint64(xpc_object_t a,size_t i,uint64_t n) {
    xpc_object_t v=xpc_uint64_create(n);
    xpc_array_set_value(a,i,v);
    xpc_release(v);
}
XV_API xpc_object_t xpc_array_create(const xpc_object_t *values,size_t n) {
    if(n>MAX_KEYS || (n && !values)) return NULL;
    xpc_object_t a=xv_new(XV_ARRAY);
    for(size_t i=0;i<n;i++) xpc_array_append_value(a,values[i]);
    return a;
}
XV_API xpc_object_t xpc_array_create_empty(void) { return xpc_array_create(NULL,0); }
XV_API size_t xpc_array_get_count(xpc_object_t a) { return a && a->kind==XV_ARRAY?a->count:0; }
XV_API xpc_object_t xpc_array_get_value(xpc_object_t a,size_t i) {
    return i<xpc_array_get_count(a)?a->slots[i].value:NULL;
}
XV_API const char *xpc_array_get_string(xpc_object_t a,size_t i) {
    return xpc_string_get_string_ptr(xpc_array_get_value(a,i));
}
XV_API bool xpc_array_apply(xpc_object_t a,bool (^visit)(size_t,xpc_object_t)) {
    if(!a || a->kind!=XV_ARRAY) return false;
    for(size_t i=0;i<a->count;i++) if(!visit(i,a->slots[i].value)) return false;
    return true;
}

#ifdef LAB_OBJECTS
XV_API xpc_object_t xpc_null_create(void) { return xv_new(XV_NULL); }
#endif
static bool xv_write(XVWire *w,const void *p,size_t n) {
    if(n>xv_bytes-w->len) return false;
    dict_copy(w->bytes+w->len,p,n);
    w->len+=n;
    return true;
}
static bool xv_byte(XVWire *w,uint8_t v) { return xv_write(w,&v,1); }
static bool xv_encode(XVWire *w,xpc_object_t x,unsigned depth,unsigned *nodes) {
    if(depth>xv_depth || ++*nodes>xv_nodes || !xv_byte(w,x->kind)) return false;
    switch(x->kind) {
        case XV_DICT: case XV_ARRAY:
            if(!xv_byte(w,x->count)) return false;
            for(unsigned i=0;i<x->count;i++) {
                if(x->kind==XV_DICT) {
                    unsigned k=chars(x->slots[i].key);
                    if(!xv_byte(w,k) || !xv_write(w,x->slots[i].key,k)) return false;
                }
                if(!xv_encode(w,x->slots[i].value,depth+1,nodes)) return false;
            }
            return true;
        case XV_STRING: case XV_DATA: {
            size_t n=x->kind==XV_STRING?xpc_string_get_length(x):xpc_data_get_length(x);
            if(n>xv_bytes || !xv_byte(w,n)) return false;
            const void *p=x->kind==XV_STRING?x->text:xpc_data_get_bytes_ptr(x);
            return !n || (p && xv_write(w,p,n));
        }
#ifdef LAB_ENDPOINTS
        case XV_DATE: return xv_write(w,&x->signed_value,8);
        case XV_UUID: return xv_write(w,x->uuid,16);
#endif
#ifdef LAB_OBJECTS
        case XV_NULL: return true;
#endif
        case XV_BOOL: return xv_byte(w,x->bits);
        case XV_INT: case XV_UINT: case XV_DOUBLE: return xv_write(w,&x->bits,8);
        default: return false;
    }
}
static bool xv_pack(XVWire *w,xpc_object_t x) {
    unsigned nodes=0;
    w->len=0;
    return x && x->kind==XV_DICT && xv_encode(w,x,1,&nodes);
}
static xpc_object_t xv_unpack(const XVTree *t,const uint8_t *p,unsigned i) {
    const XVNode *v=&t->items[i];
    if(v->kind==XV_DICT || v->kind==XV_ARRAY) {
        xpc_object_t x=v->kind==XV_DICT?xpc_dictionary_create(NULL,NULL,0):xpc_array_create_empty();
        for(unsigned j=i+1;j<v->next;j=t->items[j].next) {
            xpc_object_t child=xv_unpack(t,p,j);
            CHECK(child);
            if(v->kind==XV_DICT) xpc_dictionary_set_value(x,t->items[j].key,child);
            else xpc_array_append_value(x,child);
            xpc_release(child);
        }
        return x;
    }
    p+=v->start;
#ifdef LAB_ENDPOINTS
    if(v->kind==XV_UUID) return xpc_uuid_create(p);
#endif
#ifdef LAB_OBJECTS
    if(v->kind==XV_NULL) return xpc_null_create();
#endif
    if(v->kind==XV_STRING) return xv_text(p,v->count);
    if(v->kind==XV_DATA) return xpc_data_create(p,v->count);
    if(v->kind==XV_BOOL) return xpc_bool_create(*p);
    xpc_object_t x=xv_new(v->kind);
    dict_copy(&x->bits,p,8);
    return x;
}
