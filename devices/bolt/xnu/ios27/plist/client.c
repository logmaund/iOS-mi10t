#include "../mach/guest.h"
#include "../xpc/channel.h"

static Port directory,reply;

static void request(Body lookup,unsigned expected) {
    Response r;
    if(call(directory,reply,LOOKUP,lookup,0,&r)) finish(100);
    if(!expected) {
        if(r.right || r.body.code!=MISSING) finish(101);
        return;
    }
    if(!r.right || r.body.code || !r.body.value) finish(102);
    Dict d;
    Envelope e;
    uint64_t value,pid,count;
    reset_dict(&d);
    if(!put_text(&d,"op","run") || !put_text(&d,"name",lookup.name) ||
       !put_number(&d,"value",9) || !put_number(&d,"tag",lookup.serial) ||
       !put_data(&d,"blob","",0) || !transact(r.right,reply,&d,&e) || e.port ||
       !is_bool(&e.dict,"ok",1) || !get_number(&e.dict,"result",&value) || value!=expected ||
       !get_number(&e.dict,"pid",&pid) || pid!=r.body.value ||
       !get_number(&e.dict,"calls",&count) || count!=1 || drop_send(r.right)) finish(103);
}

__attribute__((noreturn)) void probe(void) {
    reply=reply_port();
    if(!reply || bootstrap(reply,&directory,0)) finish(104);
    request((Body){.name="org.darwin.idle",.serial=1},0);
    request((Body){.name=SERVICE_NAME,.serial=2},12);
    request((Body){.name=SCALE_NAME,.serial=3},18);
    if(drop_send(directory)) finish(105);
    finish(0);
}
