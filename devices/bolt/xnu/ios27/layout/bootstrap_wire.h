// Private, per-client namespace. Send rights and receive rights have
// distinct operations. Only a successful check-in may move a receiver.
#pragma once
#include "../mach/protocol.h"
#define BS_ALIAS "org.darwin.callback"
#define BS_INBOX "org.darwin.inbox"
#define BS_WORK "org.darwin.work"
enum { bs_register=6600,bs_checkin,bs_lookup,bs_info,bs_start,bs_wait,bs_done,
       bs_job,bs_ready,bs_drain,bs_finish,bs_status };
enum { bs_denied=1100,bs_exists=1101,bs_unknown=1102,bs_active=1103,bs_invalid=4 };
enum { bs_move_receive=16 };
static inline int bs_name(Body *b,const char *name) {
    if(!name || !*name) return 0;
    for(unsigned i=0;i<sizeof(b->name);i++) {
        b->name[i]=name[i];
        if(!name[i]) return 1;
    }
    return 0;
}
static inline int bs_make_send(Port p) {
    return trap8(-21,self_task(),p,p,MAKE_SEND,0,0,0,0);
}
static inline int bs_receive_descriptor(Right r) {
    return r.count==1 && r.disposition==bs_move_receive && r.name &&
           r.name!=UINT32_MAX && !r.type && !r.pad && !r.zero;
}
