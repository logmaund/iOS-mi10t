// Small bplist00 reader for the launch schema. Ascending object offsets,
// one- or two-byte indices, no recursion or allocation.
#pragma once
#include "../xpc/dictionary.h"

typedef struct {
    const uint8_t *data;
    unsigned offsets[65],count,root,width;
} Document;
typedef struct { const uint8_t *p; unsigned n; } Object;

static inline uint64_t big(const uint8_t *p,unsigned n) {
    uint64_t v=0;
    for(unsigned i=0;i<n;i++) v=(v<<8)|p[i];
    return v;
}

static int open_binary(Document *d,const uint8_t *p,unsigned n) {
    if(n<42 || n>2048 || !equal_bytes(p,"bplist00",8)) return 0;
    const uint8_t *trailer=p+n-32;
    unsigned width=trailer[6];
    d->width=trailer[7];
    uint64_t count=big(trailer+8,8),root=big(trailer+16,8),table=big(trailer+24,8);
    if(!width || width>2 || !d->width || d->width>2 || !count || count>64 ||
       root>=count || table<9 || table>=n-32 || table+width*count!=n-32) return 0;
    d->data=p;
    d->count=count;
    d->root=root;
    for(unsigned i=0;i<count;i++) {
        unsigned at=big(p+table+width*i,width);
        if(at>=table || (i ? at<=d->offsets[i-1] : at!=8)) return 0;
        d->offsets[i]=at;
    }
    d->offsets[count]=table;
    return 1;
}
static Object object(const Document *d,unsigned index) {
    if(index>=d->count) return (Object){0,0};
    unsigned start=d->offsets[index];
    return (Object){d->data+start,d->offsets[index+1]-start};
}
static int string_is(Object o,const char *s) {
    if(!o.n || (o.p[0]>>4)!=5) return 0;
    unsigned n=o.p[0]&15,skip=1;
    if(n==15) {
        if(o.n<3 || o.p[1]!=0x10) return 0;
        n=o.p[2]; skip=3;
    }
    return o.n==n+skip && chars(s)==n && equal_bytes(o.p+skip,s,n);
}
static int dictionary(const Document *d,Object o,unsigned size) {
    return size<15 && o.n==1+2*d->width*size && o.p[0]==0xd0+size;
}
static Object child(const Document *d,Object o,unsigned slot) {
    unsigned at=1+slot*d->width;
    if(at+d->width>o.n) return (Object){0,0};
    return object(d,big(o.p+at,d->width));
}
// Callers check the exact dictionary size and request every required key.
// A missing, unknown or duplicate key invalidates the whole record.
static Object field(const Document *d,Object dict,const char *key) {
    if(dict.n) {
        unsigned n=dict.p[0]&15;
        if(dictionary(d,dict,n)) for(unsigned i=0;i<n;i++)
            if(string_is(child(d,dict,i),key)) return child(d,dict,n+i);
    }
    return (Object){0,0};
}
static int flag(Object o,unsigned *v) {
    if(o.n!=1 || (o.p[0]!=8 && o.p[0]!=9)) return 0;
    *v=o.p[0]-8;
    return 1;
}
static int seconds(Object o,unsigned *v) {
    if(o.n<2 || o.p[0]<0x10 || o.p[0]>0x13 || o.n!=1u+(1u<<(o.p[0]-0x10))) return 0;
    uint64_t n=big(o.p+1,o.n-1);
    if(!n || n>5) return 0;
    *v=n;
    return 1;
}

typedef struct { unsigned disabled,load,on_success,interval; } Policy;
static inline int parse_policy(const uint8_t *p,unsigned n,const char *name,const char *path,Policy *out) {
    Document d;
    if(!open_binary(&d,p,n)) return 0;
    Object root=object(&d,d.root);
    if(!dictionary(&d,root,7)) return 0;
    Object mach=field(&d,root,"MachServices"),keep=field(&d,root,"KeepAlive");
    unsigned provided;
    Object program=field(&d,root,"Program");
    if(!program.n) {
        Object args=field(&d,root,"ProgramArguments");
        if(args.n!=1+d.width || args.p[0]!=0xa1) return 0;
        program=child(&d,args,0);
    }
    return string_is(field(&d,root,"Label"),name) && string_is(program,path) &&
           dictionary(&d,mach,1) && flag(field(&d,mach,name),&provided) && provided &&
           dictionary(&d,keep,1) && flag(field(&d,keep,"SuccessfulExit"),&out->on_success) &&
           flag(field(&d,root,"Disabled"),&out->disabled) &&
           flag(field(&d,root,"RunAtLoad"),&out->load) &&
           seconds(field(&d,root,"ThrottleInterval"),&out->interval);
}
