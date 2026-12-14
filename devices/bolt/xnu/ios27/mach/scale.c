// This service remains registered while the ObjC worker is replaced.
#include "guest.h"

__attribute__((noreturn)) void probe(void) {
    Port reply=reply_port(),registry=0,server=allocate_port();
    if(!reply || !server || bootstrap(reply,&registry,0)) finish(100);
    Body body={.name=SCALE_NAME,.serial=1};
    Response response;
    if(call(registry,reply,PUBLISH,body,server,&response) ||
       response.right || response.body.code || drop_send(registry)) finish(101);
    uint32_t previous=0;
    for(unsigned i=0;i<2;i++) {
        Request r;
        if(receive_request(server,&r) || r.id!=PROBE || r.right || r.body.code ||
           r.body.serial!=8 || !same_name(r.body.name,body.name) || r.body.value>1000 ||
           r.body.pid==previous || r.body.pid==response.body.pid) finish(102);
        previous=r.body.pid;
        if(answer(&r,OK,2*r.body.value,0)) finish(103);
    }
    if(drop_receive(server)) finish(104);
    finish(0);
}
