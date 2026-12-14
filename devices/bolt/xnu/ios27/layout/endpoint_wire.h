// Anonymous channels use two dedicated inboxes. A make-send descriptor
// carries each inbox's send right, never its process-local port name.
#pragma once
#include "value_wire.h"
#ifdef LAB_TRANSFER
enum { xt_invite=6520,xt_request,xt_response,xt_shutdown };
enum { xt_makeport=430,xt_makefd=431 }; // XNU bsd/kern/syscalls.master
#endif
enum { xo_invite=6510,xo_request=6511,xo_response=6512 };
enum { xe_open=6500, xe_accept=6501, xe_event=6502, xe_invite=6503 };
static int xe_connect(Port listener,Port inbox,Port *destination,unsigned *pid) {
    Port reply=allocate_port();
    if(!reply) return 0;
    Packet p;
    Dict hello;
    reset_dict(&hello);
    if(!put_number(&hello,"pid",my_pid())) return 0;
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,listener,reply,0,xe_open},&hello,1,inbox);
    p.with_port.descriptor.disposition=MAKE_SEND;
    uint32_t rc=message(&p.buf,SEND|QUEUE_CALL,reply);
    if(drop_receive(reply) || rc) return 0;
    Envelope e;
    uint64_t other;
    Header h=p.buf.h;
    if(h.id!=xe_accept || h.remote || h.local!=reply || h.voucher ||
       !decode_dict(&p,&e) || e.serial!=1 || !e.port || e.dict.count!=1 ||
       !get_number(&e.dict,"pid",&other) || !other || other>UINT32_MAX) return 0;
    *destination=e.port;
    *pid=other;
    return 1;
}
static int xe_post(Port destination,Slice tree,unsigned serial) {
    Dict d;
    Packet p;
    reset_dict(&d);
    if(!put_data(&d,"tree",tree.data,tree.len)) return 0;
    encode_dict(&p,(Header){COPY_SEND,0,destination,0,0,xe_event},&d,serial,0);
    return !message(&p.buf,SEND|QUEUE_CALL,0);
}

#ifdef XV_PROVIDER
static unsigned xe_generation,xe_requests;
static int xe_callback(const Envelope *in,Port reply) {
    Slice s;
    XVTree tree;
    if(!in->port || in->dict.count!=1 || !get_field(&in->dict,"tree",DATA,&s) ||
       !xv_validate(&tree,s)) return 0;
    Port inbox=allocate_port(),peer=0;
    unsigned pid;
    if(!inbox || !xe_connect(in->port,inbox,&peer,&pid) || pid==my_pid() ||
       drop_send(in->port) || !xe_post(peer,s,1) || drop_send(peer) || drop_receive(inbox)) return 0;
    Dict result;
    reset_dict(&result);
    Envelope ack={.serial=in->serial,.port=reply};
    return put_number(&result,"pid",my_pid()) && respond(&ack,&result,0);
}
#endif
