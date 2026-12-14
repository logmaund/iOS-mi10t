// Freestanding ARM64 guest. Layouts follow XNU's mach/message.h and the
// generated task.h in the lab. The two kernel RPCs target only this task.
#pragma once
#include "init.h"

typedef uint32_t Port;
typedef struct { uint32_t bits,size; Port remote,local,voucher; uint32_t id; } Header;
typedef struct { uint32_t count; Port name; uint32_t pad; uint16_t zero; uint8_t disposition,type; } Right;
typedef struct { uint8_t ndr[8]; uint32_t value; } Scalar;
typedef struct { Header h; Right port; Scalar index; } SetRequest;
typedef struct { Header h; Scalar index; } GetRequest;
typedef struct { Header h; Right port; } GetReply;
typedef union {
    Header h;
    SetRequest set;
    GetRequest get;
    GetReply got;
    uint8_t bytes[256]; // includes space for the trailer
} Buffer;
_Static_assert(sizeof(Header)==24 && sizeof(Right)==16 && sizeof(GetRequest)==36 &&
               sizeof(SetRequest)==52 && sizeof(GetReply)==40,"Mach task RPC layout");

enum { ALLOCATE=-16, DEALLOCATE=-18, MOD_REFS=-19, REPLY_PORT=-26, SELF=-28, MSG2=-47 };
enum { RECEIVE=1, SEND_RIGHT=17, ONCE=18, COPY_SEND=19, MAKE_SEND=20, MAKE_ONCE=21 };
enum { SEND=1, RECV=2, SEND_TIMEOUT=16, RECV_TIMEOUT=256 };
enum { GET_SPECIAL=3409, SET_SPECIAL=3410, BOOTSTRAP=4 };
#define COMPLEX 0x80000000u
#define KOBJECT_CALL 0x200000000ull
#define QUEUE_CALL 0x400000000ull

static inline uint32_t self_task(void) { return trap8(SELF,0,0,0,0,0,0,0,0); }
static inline Port allocate_port(void) {
    Port p=0;
    return trap8(ALLOCATE,self_task(),RECEIVE,(long)&p,0,0,0,0,0) ? 0 : p;
}
static inline int drop_receive(Port p) {
    return trap8(MOD_REFS,self_task(),p,RECEIVE,-1,0,0,0,0);
}
static inline int drop_send(Port p) {
    return trap8(DEALLOCATE,self_task(),p,0,0,0,0,0,0);
}
static inline Port reply_port(void) { return trap8(REPLY_PORT,0,0,0,0,0,0,0,0); }
static inline uint64_t pack(uint32_t lo,uint32_t hi) { return lo|((uint64_t)hi<<32); }
static inline uint32_t message(Buffer *b,uint64_t options,Port receive) {
    Header h={0};
    if(options&SEND) {
        h=b->h;
        options|=SEND_TIMEOUT;
    }
    if(receive) options|=RECV|RECV_TIMEOUT;
    return trap8(MSG2,(long)b,options,pack(h.bits,h.size),pack(h.remote,h.local),
                 pack(h.voucher,h.id),pack(!!(h.bits&COMPLEX),receive),receive?sizeof(*b):0,5000);
}

static inline int valid_right(Right r) {
    return r.count==1 && r.name && r.name!=UINT32_MAX && !r.type && r.disposition==SEND_RIGHT;
}
static inline Right transfer(Port p,uint8_t disposition) {
    return (Right){.count=1,.name=p,.disposition=disposition};
}

// Each process uses a single reply port for synchronous calls.
static inline int bootstrap(Port reply,Port *port,int install) {
    Buffer b;
    Scalar index={{0,0,0,0,1,0,0,0},BOOTSTRAP};
    uint32_t id=install?SET_SPECIAL:GET_SPECIAL;
    b.h=(Header){COPY_SEND|(MAKE_ONCE<<8),sizeof(GetRequest),self_task(),reply,0,id};
    if(install) {
        b.h.bits|=COMPLEX;
        b.h.size=sizeof(SetRequest);
        b.set.port=transfer(*port,MAKE_SEND);
        b.set.index=index;
    } else {
        b.get.index=index;
    }
    if(message(&b,SEND|KOBJECT_CALL,reply)) return 1;
    if(b.h.local!=reply || b.h.remote || b.h.id!=id+100) return 2;
    if(install) {
        if((b.h.bits&COMPLEX) || b.h.size!=sizeof(GetRequest) || b.get.index.value) return 3;
    } else {
        if(!(b.h.bits&COMPLEX) || b.h.size!=sizeof(GetReply) || !valid_right(b.got.port)) return 4;
        *port=b.got.port.name;
    }
    return 0;
}
