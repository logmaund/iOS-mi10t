// Invoked only after the project linker and class checks have succeeded.
#include "protocol.h"

static int serve_mach(void) {
    Port reply=reply_port(),registry=0,server=allocate_port(),other=allocate_port();
    if(!reply || !server || !other || server==other) return 160;
    int error=bootstrap(reply,&registry,0);
    if(error) return 160+error;
    Body body={.name=SERVICE_NAME,.serial=1};
    Response response;
    if(call(registry,reply,PUBLISH,body,server,&response) ||
       response.right || response.body.code!=OK) return 165;
    uint32_t broker=response.body.pid;
    body.serial++;
    if(call(registry,reply,PUBLISH,body,other,&response) ||
       response.right || response.body.code!=EXISTS || response.body.pid!=broker) return 166;
    if(drop_receive(other) || drop_send(registry)) return 167;
    uint32_t client=0;
    for(unsigned i=0;i<2;i++) {
        Request r;
        if(receive_request(server,&r) || r.id!=PROBE || r.right || r.body.code ||
           r.body.serial!=i+5 || !same_name(r.body.name,body.name) || r.body.value>1000) return 168;
        if(!i) client=r.body.pid;
        if(r.body.pid!=client || client==broker) return 169;
        int result=[BoltChild probe:(int)r.body.value];
        if(answer(&r,OK,result,0)) return 170;
    }
    return drop_receive(server) ? 171 : 0;
}
