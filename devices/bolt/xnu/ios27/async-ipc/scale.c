#include "async.h"
#include "../xpc/provider.h"

// In the first failure, complete one job and abandon the rest. In the
// optional second failure, abandon every retried job before replying.
static void interrupt_batch(int retry) {
    Port reply=reply_port(),directory=0,server=allocate_port();
    Body body={.name=SCALE_NAME,.serial=1};
    Response published;
    if(!server || !reply || bootstrap(reply,&directory,0) ||
       call(directory,reply,PUBLISH,body,server,&published) ||
       published.right || published.body.code!=OK || drop_send(directory)) finish(110);
    for(unsigned i=0;i<JOBS-(unsigned)retry;i++) {
        Envelope in;
        uint64_t value,tag;
        if(!accept_dict(server,&in) || !valid_job(&in.dict,SCALE_NAME,&value,&tag)) finish(111);
        if(!retry && !i) {
            Dict result;
            result_dict(&result,2*value,tag,1);
            if(!respond(&in,&result,0)) finish(112);
        }
    }
    syscall6(37,my_pid(),15,1,0,0,0); // SIGTERM to this guest test process only
    finish(113);
}

__attribute__((noreturn)) void probe(uint64_t *stack) {
    if(stack[0]>1) interrupt_batch(stack[0]==3);
    finish(serve_dictionary());
}
