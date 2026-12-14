// Separate guest programs use a private Mach registry. No external services.
#include "../mach/guest.h"

static Body names[]={{.name="org.darwin.left"},{.name="org.darwin.right"}};
static Body hidden={.name="org.darwin.off"};

static void publish(Port directory,Port reply,Body body,Port p,unsigned expected) {
    Response r;
    if(call(directory,reply,PUBLISH,body,p,&r) || r.right || r.body.code!=expected) finish(101);
}
static void worker(Port directory,Port reply) {
    Port a=allocate_port(),b=allocate_port();
    if(!a || !b || a==b) finish(102);
    publish(directory,reply,hidden,a,MISSING);
    publish(directory,reply,names[0],a,OK);
    publish(directory,reply,names[0],b,EXISTS);
    publish(directory,reply,names[1],b,OK);
    for(unsigned i=0;i<2;i++) {
        Request r;
        if(receive_request(i?b:a,&r) || r.id!=PROBE || r.right ||
           !same_name(r.body.name,names[i].name) || r.body.value!=10 ||
           answer(&r,OK,10+i+1,0)) finish(103);
    }
    if(drop_receive(a) || drop_receive(b)) finish(104);
}

static Port lookup(Port directory,Port reply,Body name,int active,uint32_t *owner) {
    Response r;
    if(call(directory,reply,LOOKUP,name,0,&r)) finish(105);
    if(!active) {
        if(r.right || r.body.code!=MISSING || r.body.value) finish(106);
    } else {
        if(!r.right || r.body.code!=OK || !r.body.value ||
           (*owner && *owner!=r.body.value)) finish(107);
        *owner=r.body.value;
    }
    return r.right;
}

__attribute__((noreturn)) void probe(uint64_t *stack) {
    Port reply=reply_port(),directory=0;
    if(!reply || bootstrap(reply,&directory,0)) finish(108);
    if(stack[0]==1) worker(directory,reply);
    else {
        int active=stack[0]==2;
        uint32_t owner=0;
        lookup(directory,reply,hidden,0,&owner);
        Port a=lookup(directory,reply,names[0],active,&owner);
        Port b=lookup(directory,reply,names[1],active,&owner);
        if(active) {
            if(a==b) finish(109);
            for(unsigned i=0;i<2;i++) {
                Response r;
                names[i].value=10;
                if(call(i?b:a,reply,PROBE,names[i],0,&r) || r.right || r.body.code ||
                   r.body.pid!=owner || r.body.value!=11+i) finish(110);
            }
            if(drop_send(a) || drop_send(b)) finish(111);
        }
    }
    if(drop_send(directory)) finish(112);
    finish(0);
}
