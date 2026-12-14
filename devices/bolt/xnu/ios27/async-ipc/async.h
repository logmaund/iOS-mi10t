#pragma once
#include "../mach/guest.h"
#include "../xpc/channel.h"

enum { CLIENTS=2, PER_CLIENT=2, JOBS=CLIENTS*PER_CLIENT };
enum { LOST=0, COMPLETE=1, SEND_ONCE_NOTE=0107 }; // mach/notify.h

// Separate sends and receives. Each caller chooses its own serial namespace.
static inline void submit(Port to,Port inbox,uint32_t serial,const Dict *d) {
    Packet packet;
    encode_dict(&packet,(Header){COPY_SEND|(MAKE_ONCE<<8),0,to,inbox,0,REQUEST_ID},d,serial,0);
    if(message(&packet.buf,SEND|QUEUE_CALL,0)) finish(80);
}

static inline int collect(Port inbox,Envelope *e) {
    Packet p;
    if(message(&p.buf,0,inbox)) finish(81);
    Header h=p.buf.h;
    if(h.local!=inbox || h.remote || (h.bits&COMPLEX)) finish(82);
    // A send-once notification carries no application serial. The manager
    // gives each pending provider call its own receive right for this reason.
    if(h.id==SEND_ONCE_NOTE && h.size==sizeof(Header)) return LOST;
    if(h.id!=RESPONSE_ID || !decode_dict(&p,e) || e->port) finish(83);
    return COMPLETE;
}

static inline void make_job(Dict *d,const char *name,uint64_t value,uint64_t tag) {
    reset_dict(d);
    if(!put_text(d,"name",name) || !put_text(d,"op","run") ||
       !put_number(d,"value",value) || !put_number(d,"tag",tag) ||
       !put_data(d,"blob",&tag,sizeof(tag))) finish(84);
}

static inline int valid_job(const Dict *d,const char *name,uint64_t *input,uint64_t *tag) {
    Slice blob;
    return job_fields(d,input,tag,&blob) && is_text(d,"name",name) &&
           blob.len==sizeof(*tag) && equal_bytes(blob.data,tag,blob.len);
}
static inline void result_dict(Dict *d,uint64_t value,uint64_t tag,unsigned count) {
    reset_dict(d);
    if(!put_bool(d,"ok",1) || !put_number(d,"pid",my_pid()) ||
       !put_number(d,"result",value) || !put_number(d,"calls",count) ||
       !put_number(d,"tag",tag) || !put_data(d,"blob",&tag,sizeof(tag))) finish(85);
}

static inline void verify_result(const Dict *d,uint64_t value,uint64_t tag,uint32_t pid,unsigned count) {
    uint64_t result,echo,from,calls;
    Slice blob;
    if(!is_bool(d,"ok",1) || !get_number(d,"result",&result) || result!=value ||
       !get_number(d,"tag",&echo) || echo!=tag || !get_number(d,"pid",&from) || from!=pid ||
       !get_number(d,"calls",&calls) || calls!=count || !get_field(d,"blob",DATA,&blob) ||
       blob.len!=sizeof(tag) || !equal_bytes(blob.data,&tag,sizeof(tag))) finish(86);
}
