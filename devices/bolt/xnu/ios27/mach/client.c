#include "guest.h"

typedef struct { Port port; uint32_t pid; } Service;
static uint32_t broker;
static Port registry,reply;

static Service lookup(Body name,int present) {
    Response r;
    if(call(registry,reply,LOOKUP,name,0,&r)) finish(52);
    if(!broker) broker=r.body.pid;
    if(r.body.pid!=broker) finish(53);
    if(present) {
        if(r.body.code!=OK || !r.right || r.right==registry ||
           !r.body.value || r.body.value==broker || r.body.value==my_pid()) finish(54);
    } else if(r.body.code!=MISSING || r.right || r.body.value) finish(55);
    return (Service){r.right,r.body.value};
}

static uint32_t invoke(Service service,Body name,uint32_t serial,uint32_t value) {
    Response r;
    name.serial=serial;
    name.value=value;
    if(call(service.port,reply,PROBE,name,0,&r) || r.right || r.body.code ||
       r.body.pid!=service.pid) finish(56);
    return r.body.value;
}

__attribute__((noreturn)) void probe(uint64_t *stack) {
    // Extra arguments select a lookup after the registry reaps a service.
    uint64_t argc=stack[0];
    if(argc<1 || argc>3) finish(50);
    reply=reply_port();
    if(!reply || bootstrap(reply,&registry,0)) finish(51);
    Body name={.name=SERVICE_NAME,.serial=4};
    Body scale={.name=SCALE_NAME,.serial=7};
    if(argc>1) {
        lookup(argc==2 ? name : scale,0);
        if(drop_send(registry)) finish(57);
        finish(0);
    }
    lookup((Body){.name=UNKNOWN_NAME,.serial=3},0);
    Service a=lookup(name,1),b=lookup(scale,1);
    if(a.pid==b.pid || a.port==b.port || drop_send(registry)) finish(58);
    // No further contact with the registry. Each result feeds the next RPC.
    uint32_t first=invoke(a,name,5,9);
    uint32_t second=invoke(b,scale,8,first);
    uint32_t third=invoke(a,name,6,second+13);
    if(first!=12 || second!=24 || third!=40) finish(59);
    if(drop_send(a.port) || drop_send(b.port)) finish(57);
    finish(0);
}
