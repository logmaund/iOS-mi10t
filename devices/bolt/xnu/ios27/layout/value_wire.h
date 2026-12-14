// Bounded tree format inside the project's existing dictionary channel.
// A frame contains exactly one dictionary, with length-prefixed UTF-8 keys.
// Scalars use a tag followed by a fixed width or a one-byte length.
#pragma once
#include "../xpc/channel.h"
enum { XV_DICT=1,XV_ARRAY,XV_STRING,XV_INT,XV_UINT,XV_DOUBLE,XV_BOOL,XV_DATA,XV_CONN,XV_DATE,XV_UUID,XV_ENDPOINT,XV_NULL,XV_ERROR,XV_FD };
enum { xv_request=6400,xv_bytes=100,xv_nodes=32,xv_depth=6 };
typedef struct { uint8_t bytes[xv_bytes]; unsigned len; } XVWire;
typedef struct { char key[17]; uint8_t kind,count,start,next; } XVNode;
typedef struct { XVNode items[xv_nodes]; unsigned used,pos; } XVTree;

static int xv_utf8(const uint8_t *s,unsigned n) {
    for(unsigned i=0;i<n;) {
        unsigned c=s[i++];
        if(!c) return 0;
        if(c<128) continue;
        if(c<194 || c>244) return 0;
        unsigned extra=c<224?1:c<240?2:3;
        if(n-i<extra) return 0;
        if((c==224 && s[i]<160) || (c==237 && s[i]>=160) ||
           (c==240 && s[i]<144) || (c==244 && s[i]>=144)) return 0;
        while(extra--) if((s[i++]&192)!=128) return 0;
    }
    return 1;
}
static int xv_parse(XVTree *t,Slice s,unsigned depth,int keyed) {
    if(depth>xv_depth || t->used==xv_nodes || t->pos>=s.len) return 0;
    XVNode *v=&t->items[t->used++];
    if(keyed) {
        unsigned k=s.data[t->pos++];
        if(!k || k>16 || k>=s.len-t->pos || !xv_utf8(s.data+t->pos,k)) return 0;
        dict_copy(v->key,s.data+t->pos,k);
        v->key[k]=0;
        t->pos+=k;
    }
    v->kind=s.data[t->pos++];
    if(v->kind==XV_DICT || v->kind==XV_ARRAY) {
        if(t->pos==s.len) return 0;
        v->count=s.data[t->pos++];
        if(v->count>MAX_KEYS) return 0;
        unsigned first=t->used;
        for(unsigned i=0;i<v->count;i++) {
            unsigned child=t->used;
            if(!xv_parse(t,s,depth+1,v->kind==XV_DICT)) return 0;
            if(v->kind==XV_DICT) for(unsigned j=first;j<child;j=t->items[j].next) {
                unsigned n=chars(t->items[j].key);
                if(n==chars(t->items[child].key) &&
                   equal_bytes(t->items[j].key,t->items[child].key,n)) return 0;
            }
        }
    } else {
        switch(v->kind) {
#ifdef LAB_ENDPOINTS
            case XV_DATE: v->count=8; break;
            case XV_UUID: v->count=16; break;
#endif
#ifdef LAB_OBJECTS
            case XV_NULL: v->count=0; break;
#endif
            case XV_BOOL: v->count=1; break;
            case XV_INT: case XV_UINT: case XV_DOUBLE: v->count=8; break;
            case XV_STRING: case XV_DATA:
                if(t->pos==s.len) return 0;
                v->count=s.data[t->pos++];
                break;
            default: return 0;
        }
        v->start=t->pos;
        if(v->count>s.len-t->pos) return 0;
        if(v->kind==XV_BOOL && s.data[t->pos]>1) return 0;
        if(v->kind==XV_STRING && !xv_utf8(s.data+t->pos,v->count)) return 0;
        t->pos+=v->count;
    }
    v->next=t->used;
    return 1;
}
static inline int xv_validate(XVTree *t,Slice s) {
    t->used=t->pos=0;
    return s.len<=xv_bytes && xv_parse(t,s,1,0) && t->pos==s.len && t->items[0].kind==XV_DICT;
}

#ifdef XV_PROVIDER
static const XVNode *xv_field(const XVTree *t,const XVNode *parent,const char *key) {
    if(!parent || parent->kind!=XV_DICT) return NULL;
    for(const XVNode *v=parent+1;v<t->items+parent->next;v=t->items+v->next)
        if(chars(key)==chars(v->key) && equal_bytes(v->key,key,chars(key))) return v;
    return NULL;
}
// The service interprets the nested job, changes only the signed input and
// preserves every other byte, including unsigned and floating point payloads.
static int xv_scale(Slice s,Dict *out) {
    XVTree t;
    if(!xv_validate(&t,s)) return 0;
    const XVNode *job=xv_field(&t,t.items,"job");
    const XVNode *args=xv_field(&t,job,"args");
    if(!args || args->kind!=XV_ARRAY || !args->count || args[1].kind!=XV_INT) return 0;
    unsigned offset=args[1].start;
    int64_t n;
    dict_copy(&n,s.data+offset,8);
    if(n<INT64_MIN/2 || n>INT64_MAX/2) return 0;
    n*=2;
    uint8_t result[xv_bytes];
    dict_copy(result,s.data,s.len);
    dict_copy(result+offset,&n,8);
    return put_data(out,"tree",result,s.len);
}
static int xv_serve(const Envelope *in,Port reply) {
    Slice s;
    Dict out;
    reset_dict(&out);
    int ok=in->dict.count==1 && get_field(&in->dict,"tree",DATA,&s) && xv_scale(s,&out);
    Envelope request={.serial=in->serial,.port=reply};
    return put_bool(&out,"ok",ok) && put_number(&out,"pid",my_pid()) && respond(&request,&out,0);
}
#endif
