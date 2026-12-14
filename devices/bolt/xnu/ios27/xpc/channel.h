// Dictionary requests use the existing guest Mach transport. Responses
// can transfer one send right so the client can call the provider directly.
#pragma once
#include "../mach/protocol.h"
#include "dictionary.h"

enum { REQUEST_ID=6100, RESPONSE_ID=6200 };
typedef struct { uint32_t serial; uint8_t version,count,len,reserved; uint8_t bytes[CAPACITY]; } Frame;
typedef union {
    Buffer buf;
    struct { Header h; Frame payload; } simple;
    struct { Header h; Right descriptor; Frame payload; } with_port;
} Packet;
typedef struct { Dict dict; Port port; uint32_t serial; } Envelope;
_Static_assert(sizeof(Packet)==sizeof(Buffer) && sizeof(Frame)==136,"Mach packet layout");

static void encode_dict(Packet *p,Header h,const Dict *d,uint32_t serial,Port endpoint) {
    Frame *f=&p->simple.payload;
    unsigned padded=(d->len+3u)&~3u;
    h.size=sizeof(Header)+8+padded;
    if(endpoint) {
        h.bits|=COMPLEX;
        h.size+=sizeof(Right);
        p->with_port.descriptor=transfer(endpoint,COPY_SEND);
        f=&p->with_port.payload;
    }
    p->buf.h=h;
    f->serial=serial;
    f->version=1;
    f->count=d->count;
    f->len=d->len;
    f->reserved=0;
    dict_copy(f->bytes,d->bytes,d->len);
    for(unsigned i=d->len;i<padded;i++) f->bytes[i]=0;
}

static int decode_dict(const Packet *p,Envelope *e) {
    const Header h=p->buf.h;
    const Frame *f=&p->simple.payload;
    unsigned base=sizeof(Header)+8;
    e->port=0;
    if(h.bits&COMPLEX) {
        base+=sizeof(Right);
        if(h.size<base || !valid_right(p->with_port.descriptor)) return 0;
        e->port=p->with_port.descriptor.name;
        f=&p->with_port.payload;
    }
    if(h.size<base || f->version!=1 || f->reserved || !f->serial || f->len>CAPACITY ||
       h.size!=base+((f->len+3u)&~3u)) return 0;
    for(unsigned i=f->len;i<h.size-base;i++) if(f->bytes[i]) return 0;
    e->serial=f->serial;
    return parse_dict(&e->dict,f->bytes,f->len,f->count);
}

static inline int transact(Port port,Port reply,const Dict *d,Envelope *e) {
    static uint32_t next;
    Packet p;
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,port,reply,0,REQUEST_ID},d,++next,0);
    if(message(&p.buf,SEND|QUEUE_CALL,reply)) return 0;
    Header h=p.buf.h;
    return h.local==reply && !h.remote && h.id==RESPONSE_ID &&
           decode_dict(&p,e) && e->serial==next;
}
static inline int accept_dict(Port server,Envelope *e) {
    Packet p;
    if(message(&p.buf,0,server)) return 0;
    Header h=p.buf.h;
    if(h.id!=REQUEST_ID || h.local!=server || !h.remote || (h.bits&31)!=ONCE ||
       (h.bits&COMPLEX) || !decode_dict(&p,e)) return 0;
    e->port=h.remote;
    return 1;
}
static inline int respond(const Envelope *request,const Dict *d,Port endpoint) {
    Packet p;
    encode_dict(&p,(Header){ONCE,0,request->port,0,0,RESPONSE_ID},d,request->serial,endpoint);
    return message(&p.buf,SEND|QUEUE_CALL,0)==0;
}
static inline int job_fields(const Dict *d,uint64_t *value,uint64_t *tag,Slice *blob) {
    return d->count==5 && is_text(d,"op","run") &&
        get_number(d,"value",value) && *value<=1000 &&
        get_number(d,"tag",tag) && get_field(d,"blob",DATA,blob) && blob->len<=16;
}
