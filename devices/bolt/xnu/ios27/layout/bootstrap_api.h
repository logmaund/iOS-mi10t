#pragma once
#include "bootstrap_wire.h"
#define BS_API __attribute__((used,noinline))

// A fresh reply port per call prevents an old response from satisfying a
// later lookup. The small directory payload carries no task-local names.
static int bs_query(Port directory_port,unsigned op,const char *name,Port send,
                    Port *out,unsigned *value) {
    if(out) *out=0;
    Body b={.serial=1,.pid=my_pid()};
    if(!directory_port || !bs_name(&b,name)) return bs_invalid;
    Port reply=allocate_port();
    if(!reply) return bs_invalid;
    Wire w;
    encode(&w,(Header){COPY_SEND|(MAKE_ONCE<<8),0,directory_port,reply,0,op},b,send,COPY_SEND);
    int rc=message(&w.buf,SEND|QUEUE_CALL,reply);
    if(drop_receive(reply) || rc) return bs_invalid;
    Header h=w.buf.h;
    Body result;
    Port received=0;
    if(h.local!=reply || h.remote || h.voucher || h.id!=op+100) return bs_invalid;
    if(op==bs_checkin && (h.bits&COMPLEX)) {
        if(h.size!=sizeof(WithRight) || !bs_receive_descriptor(w.complex.right)) return bs_invalid;
        result=w.complex.body;
        received=w.complex.right.name;
    } else if(decode(&w,&result,&received)) return bs_invalid;
    if(!result.pid || result.pid==my_pid() || !same_name(result.name,b.name) ||
       result.serial!=b.serial || !!received!=(!result.code && !!out)) {
        if(received) {
            if(op==bs_checkin) drop_receive(received);
            else drop_send(received);
        }
        return bs_invalid;
    }
    if(out) *out=received;
    if(value) *value=result.value;
    return result.code;
}
BS_API int bootstrap_register2(Port bp,const char *name,Port port,uint64_t flags) {
    if(flags || !port) return bs_invalid;
    return bs_query(bp,bs_register,name,port,NULL,NULL);
}
BS_API int bootstrap_check_in(Port bp,const char *name,Port *out) {
    if(!out) return bs_invalid;
    return bs_query(bp,bs_checkin,name,0,out,NULL);
}
BS_API int bootstrap_look_up2(Port bp,const char *name,Port *out,int target,uint64_t flags) {
    if(!out) return bs_invalid;
    *out=0;
    if(target || flags) return bs_invalid;
    return bs_query(bp,bs_lookup,name,0,out,NULL);
}
BS_API const char *bootstrap_strerror(int code) {
    if(!code) return "Success";
    if(code==bs_unknown) return "Unknown service";
    if(code==bs_active) return "Service active";
    if(code==bs_exists) return "Name already in use";
    if(code==bs_denied) return "Not privileged";
    return "Invalid request";
}

// One event-loop owner per process. Retaining a token keeps the same job
// alive. Only its last release removes that job from the drain count.
typedef struct { unsigned refs; char label[32]; } BSToken;
typedef BSToken *os_transaction_t;
static struct { BSToken jobs[4]; unsigned live,draining; } bs_lifetime;
BS_API os_transaction_t os_transaction_create(const char *label) {
    if(!label || !*label || bs_lifetime.draining) return NULL;
    for(unsigned i=0;i<4;i++) {
        BSToken *job=&bs_lifetime.jobs[i];
        if(job->refs) continue;
        for(unsigned k=0;k<sizeof(job->label);k++) {
            job->label[k]=label[k];
            if(!label[k]) {
                job->refs=1;
                bs_lifetime.live++;
                return job;
            }
        }
        return NULL;
    }
    return NULL;
}
static inline os_transaction_t bs_retain(os_transaction_t t) {
    if(!t || !t->refs || t->refs==UINT32_MAX) return NULL;
    t->refs++;
    return t;
}
static inline int bs_release(os_transaction_t t) {
    if(!t || !t->refs) return 0;
    if(!--t->refs) bs_lifetime.live--;
    return 1;
}
static inline int bs_should_exit(void) {
    return bs_lifetime.draining && !bs_lifetime.live;
}
#undef BS_API
