#include "async.h"

__attribute__((noreturn)) void probe(uint64_t *stack) {
    Port reply=reply_port(),inbox=allocate_port(),directory=0;
    if(!reply || !inbox || bootstrap(reply,&directory,0)) finish(100);
    uint32_t pid=my_pid();
    for(unsigned serial=1;serial<=PER_CLIENT;serial++) {
        Dict job;
        make_job(&job,"pipeline",pid%100+serial,pack(serial,pid));
        submit(directory,inbox,serial,&job);
    }

    // Each process uses the same two serials on its own reply port.
    // Require reverse arrival order and match results by serial and PID.
    for(unsigned n=PER_CLIENT;n;n--) {
        Envelope e;
        uint64_t value,tag;
        if(!collect(inbox,&e) || e.serial!=n || !get_number(&e.dict,"tag",&tag) ||
           tag!=pack(n,pid)) finish(101);
        if(stack[0]==2) {
            if(e.dict.count!=3 || !is_bool(&e.dict,"ok",0) ||
               !is_text(&e.dict,"error","dependency unavailable")) finish(103);
        } else if(!is_bool(&e.dict,"ok",1) || !get_number(&e.dict,"result",&value) ||
                  value!=2*(pid%100+n)+3) finish(104);
    }
    if(drop_receive(inbox) || drop_send(directory)) finish(102);
    finish(0);
}
