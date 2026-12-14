// Project format for small, flat dictionaries. Each entry carries the key
// length, type, value length, key and value. Numbers are little endian.
#pragma once
#include <stdint.h>

enum { TEXT=1, NUMBER, BOOLEAN, DATA, CAPACITY=128, MAX_KEYS=8 };
typedef struct { uint8_t len,count,bytes[CAPACITY]; } Dict;
typedef struct { const uint8_t *data; unsigned len; } Slice;

static inline unsigned chars(const char *s) {
    unsigned n=0;
    while(s[n]) n++;
    return n;
}
static inline int equal_bytes(const void *a,const void *b,unsigned n) {
    const uint8_t *p=a,*q=b;
    for(unsigned i=0;i<n;i++) if(p[i]!=q[i]) return 0;
    return 1;
}
static inline void dict_copy(void *a,const void *b,unsigned n) {
    uint8_t *p=a;
    const uint8_t *q=b;
    for(unsigned i=0;i<n;i++) p[i]=q[i];
}
static inline int ascii(const uint8_t *s,unsigned n) {
    for(unsigned i=0;i<n;i++) if(s[i]<32 || s[i]>126) return 0;
    return 1;
}
static inline int valid_value(unsigned type,const uint8_t *data,unsigned len) {
    switch(type) {
    case TEXT: return ascii(data,len);
    case NUMBER: return len==8;
    case BOOLEAN: return len==1 && data[0]<=1;
    case DATA: return 1;
    default: return 0;
    }
}
static inline void reset_dict(Dict *d) { d->len=d->count=0; }

// Only search the already validated prefix, including while decoding.
static inline const uint8_t *find_key(const Dict *d,const void *key,unsigned n) {
    for(unsigned i=0;i<d->len;) {
        const uint8_t *p=d->bytes+i;
        if(p[0]==n && equal_bytes(p+3,key,n)) return p;
        i+=3+p[0]+p[2];
    }
    return 0;
}
static int add_field(Dict *d,const void *key,unsigned n,unsigned type,const void *value,unsigned len) {
    if(!n || n>16 || d->count>=MAX_KEYS || len>CAPACITY || d->len+3+n+len>CAPACITY ||
       !ascii(key,n) || !valid_value(type,value,len) || find_key(d,key,n)) return 0;
    uint8_t *p=d->bytes+d->len;
    p[0]=n; p[1]=type; p[2]=len;
    dict_copy(p+3,key,n);
    dict_copy(p+3+n,value,len);
    d->len+=3+n+len;
    d->count++;
    return 1;
}
static inline int put_text(Dict *d,const char *k,const char *v) {
    return add_field(d,k,chars(k),TEXT,v,chars(v));
}
static inline int put_number(Dict *d,const char *k,uint64_t v) {
    uint8_t bytes[8];
    for(unsigned i=0;i<8;i++) bytes[i]=v>>(8*i);
    return add_field(d,k,chars(k),NUMBER,bytes,8);
}
static inline int put_bool(Dict *d,const char *k,uint8_t v) {
    return add_field(d,k,chars(k),BOOLEAN,&v,1);
}
static inline int put_data(Dict *d,const char *k,const void *v,unsigned n) {
    return add_field(d,k,chars(k),DATA,v,n);
}
static inline int get_field(const Dict *d,const char *k,unsigned type,Slice *s) {
    const uint8_t *p=find_key(d,k,chars(k));
    if(!p || p[1]!=type) return 0;
    s->data=p+3+p[0]; s->len=p[2];
    return 1;
}
static inline int is_text(const Dict *d,const char *k,const char *v) {
    Slice s;
    return get_field(d,k,TEXT,&s) && s.len==chars(v) && equal_bytes(s.data,v,s.len);
}
static inline int is_bool(const Dict *d,const char *k,int v) {
    Slice s;
    return get_field(d,k,BOOLEAN,&s) && *s.data==v;
}
static inline int get_number(const Dict *d,const char *k,uint64_t *v) {
    Slice s;
    if(!get_field(d,k,NUMBER,&s)) return 0;
    *v=0;
    for(unsigned i=0;i<8;i++) *v|=(uint64_t)s.data[i]<<(8*i);
    return 1;
}
static inline int parse_dict(Dict *d,const uint8_t *p,unsigned size,unsigned fields) {
    reset_dict(d);
    if(size>CAPACITY || fields>MAX_KEYS) return 0;
    while(size) {
        if(size<3) return 0;
        unsigned width=3+p[0]+p[2];
        if(width>size || !add_field(d,p+3,p[0],p[1],p+3+p[0],p[2])) return 0;
        p+=width;
        size-=width;
    }
    return d->count==fields;
}
