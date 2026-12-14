// The replacement runs the existing dictionary provider. The first process
// is deterministic so the deadline test needs no timing guesses.
#include "../async-ipc/async.h"
#ifdef LAB_XPC_DATA
#include "data_provider.h"
#endif
#include "../xpc/provider.h"
#ifdef LAB_REGISTRY
#include "bootstrap_service.h"
#endif

static void first_generation(void) {
    Port reply=reply_port(),directory=0,server=allocate_port();
    Body registration={.name=SCALE_NAME,.serial=1};
    Response ack;
    if(!reply || !server || bootstrap(reply,&directory,0) ||
       call(directory,reply,PUBLISH,registration,server,&ack) || ack.right ||
       ack.body.code!=OK || drop_send(directory)) finish(110);

    Envelope jobs[4];
    uint64_t values[4],tags[4];
    for(unsigned i=0;i<4;i++) {
        if(!accept_dict(server,&jobs[i]) || jobs[i].serial!=i+1 ||
           !valid_job(&jobs[i].dict,SCALE_NAME,&values[i],&tags[i])) finish(111);
        if(i==2) {
            // Three requests are outstanding. Reply to 2 then 1. Keep 3's
            // send-once right until the client's timeout callback submits 4.
            for(unsigned n=0;n<2;n++) {
                Dict out;
                result_dict(&out,2*values[1-n],tags[1-n],n+1);
                if(!respond(&jobs[1-n],&out,0)) finish(112);
            }
        }
    }
    Dict late;
    result_dict(&late,2*values[2],tags[2],3);
    if(!respond(&jobs[2],&late,0)) finish(113);
    // Exiting with request 4's send-once right generates MACH_NOTIFY_SEND_ONCE.
    // This process deliberately never performs the fourth calculation.
    finish(0);
}

__attribute__((noreturn)) void probe(uint64_t *stack) {
#ifdef LAB_REGISTRY
    if(stack[0]==4) finish(bs_worker());
#endif
    if(stack[0]==2) first_generation();
#ifdef LAB_ENDPOINTS
    if(stack[0]==3) {
        const char *role=(const char *)stack[3];
        xe_generation=role[0]=='i'?3:4;
        int rc=serve_dictionary();
        // The interrupted call must never be sent to the new provider.
        if(xe_generation!=4 || xe_requests!=1) finish(115);
        finish(rc);
    }
#endif
    if(stack[0]!=1) finish(114);
    finish(serve_dictionary());
}
