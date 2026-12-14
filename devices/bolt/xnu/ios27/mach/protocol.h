// The private registry uses fixed-size names. Only publish and successful
// lookup replies carry a Mach descriptor. No process-local port number is
// ever passed in the inline data.
#pragma once
#include "ports.h"
enum { PUBLISH=6001, LOOKUP=6002, PROBE=6003 };
enum { OK=0, EXISTS=1, MISSING=2 };
#define SERVICE_NAME "org.darwin.probe"
#define SCALE_NAME "org.darwin.scale"
#define UNKNOWN_NAME "org.darwin.probf"
typedef struct { char name[24]; uint32_t serial,code,value,pid; } Body;
typedef struct { Header h; Body body; } Plain;
typedef struct { Header h; Right right; Body body; } WithRight;
typedef union { Buffer buf; Plain plain; WithRight complex; } Wire;
_Static_assert(sizeof(Plain)==64 && sizeof(WithRight)==80,"IPC wire format");

static inline uint32_t my_pid(void) { return syscall6(SYS_getpid,0,0,0,0,0,0); }
static inline int same_name(const char *a,const char *b) {
    for(unsigned i=0;i<24;i++) if(a[i]!=b[i]) return 0;
    return 1;
}
static inline void encode(Wire *w,Header h,Body body,Port port,uint8_t disposition) {
    if(port) {
        h.bits|=COMPLEX;
        h.size=sizeof(WithRight);
        w->complex=(WithRight){h,transfer(port,disposition),body};
    } else {
        h.size=sizeof(Plain);
        w->plain=(Plain){h,body};
    }
}
static inline int decode(Wire *w,Body *body,Port *port) {
    Header h=w->buf.h;
    if(h.bits&COMPLEX) {
        if(h.size!=sizeof(WithRight) || !valid_right(w->complex.right)) return 1;
        *port=w->complex.right.name;
        *body=w->complex.body;
    } else {
        if(h.size!=sizeof(Plain)) return 1;
        *port=0;
        *body=w->plain.body;
    }
    return !body->pid || body->pid==my_pid() || !body->name[0] || body->name[23];
}

typedef struct { Port to,right; uint32_t id; Body body; } Request;
static inline int receive_request(Port server,Request *request) {
    Wire w;
    if(message(&w.buf,0,server)) return 1;
    Header h=w.buf.h;
    if(h.local!=server || !h.remote || (h.bits&31)!=ONCE) return 2;
    request->to=h.remote;
    request->id=h.id;
    return decode(&w,&request->body,&request->right);
}
static inline int answer(Request *request,uint32_t status,uint32_t value,Port send) {
    Wire w;
    Body body=request->body;
    body.pid=my_pid();
    body.code=status;
    body.value=value;
    encode(&w,(Header){ONCE,0,request->to,0,0,request->id+100},body,send,COPY_SEND);
    return message(&w.buf,SEND|QUEUE_CALL,0)!=0;
}
typedef struct { Body body; Port right; } Response;
static inline int call(Port server,Port reply,uint32_t id,Body body,Port publish,Response *out) {
    Wire w;
    body.pid=my_pid();
    encode(&w,(Header){COPY_SEND|(MAKE_ONCE<<8),0,server,reply,0,id},body,publish,MAKE_SEND);
    if(message(&w.buf,SEND|QUEUE_CALL,reply)) return 1;
    Header h=w.buf.h;
    if(h.local!=reply || h.remote || h.id!=id+100 || decode(&w,&out->body,&out->right)) return 2;
    return body.serial!=out->body.serial || !same_name(body.name,out->body.name);
}
