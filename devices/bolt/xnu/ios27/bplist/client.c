#include "../mach/guest.h"
#include "../xpc/channel.h"
#include "overrides.h"

__attribute__((noreturn)) void probe(void) {
    Port reply=reply_port(),directory=0;
    if(!reply || bootstrap(reply,&directory,0)) finish(100);
    unsigned found=0;
    for(unsigned i=0;i<2;i++) {
        Body q={.name=SERVICE_NAME,.serial=i+1};
        if(i) dict_copy(q.name,SCALE_NAME,sizeof(SCALE_NAME));
        Response r;
        if(call(directory,reply,LOOKUP,q,0,&r)) finish(101);
        if(r.body.code==MISSING && !r.right) continue;
        if(r.body.code || !r.right || found) finish(102);
        Dict d;
        Envelope e;
        uint64_t result,pid;
        reset_dict(&d);
        if(!put_text(&d,"name",q.name) || !put_text(&d,"op","run") ||
           !put_number(&d,"tag",q.serial) || !put_number(&d,"value",9) ||
           !put_data(&d,"blob","",0) || !transact(r.right,reply,&d,&e) || e.port ||
           !is_bool(&e.dict,"ok",1) || !get_number(&e.dict,"pid",&pid) || pid!=r.body.value ||
           !get_number(&e.dict,"result",&result) || result!=(i?18:12) || drop_send(r.right)) finish(103);
        found=i+1;
    }
    if(!found) finish(104);
    if(found==1) {
        // Request the override only after both the enabled and disabled
        // lookups have been checked. This takes effect on the next boot.
        Body q={.name=SERVICE_NAME,.serial=3,.value=1};
        Response r;
        if(call(directory,reply,SAVE_DISABLED,q,0,&r) || r.body.code || r.right) finish(105);
        LOG("client verified 12 and requested scale for next boot");
    } else LOG("client verified 18 with saved override");
    if(drop_send(directory)) finish(106);
    finish(0);
}
