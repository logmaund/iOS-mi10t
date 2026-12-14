#include "lifecycle.h"

static Service catalog[]={
    {SERVICE_NAME,"add3","/bin/worker",0,0,0},
    {SCALE_NAME,"double","/bin/scale",0,0,0}
};
#define COUNT (sizeof(catalog)/sizeof(catalog[0]))

static Service *resolve(const Dict *d) {
    for(unsigned i=0;i<COUNT;i++)
        if(is_text(d,"name",catalog[i].name)) return catalog+i;
    return NULL;
}

static void reject(Dict *out,const char *reason) {
    if(!put_bool(out,"ok",0) || !put_text(out,"error",reason)) finish(68);
}

static void list_service(const Dict *d,Dict *out) {
    uint64_t index;
    if(d->count!=2 || !get_number(d,"index",&index)) return reject(out,"bad index");
    if(index>=COUNT) return reject(out,"end");
    Service *s=catalog+index;
    if(!put_bool(out,"ok",1) || !put_text(out,"name",s->name) ||
       !put_text(out,"kind",s->kind) || !put_bool(out,"running",!!s->endpoint) ||
       !put_number(out,"pid",s->pid) || !put_number(out,"starts",s->starts)) finish(69);
}

static int dispatch(Envelope *in) {
    const Dict *d=&in->dict;
    Dict out;
    reset_dict(&out);
    int done=0;
    if(is_text(d,"op","list")) {
        list_service(d,&out);
    } else if(d->count==1 && is_text(d,"op","done")) {
        for(unsigned i=0;i<COUNT;i++) if(catalog[i].endpoint) finish(70);
        if(!put_bool(&out,"ok",1)) finish(71);
        done=1;
    } else {
        Service *s=resolve(d);
        uint64_t value,tag;
        Slice blob;
        if(!s) reject(&out,"unknown");
        else if(is_text(d,"op","retire") && d->count==2) {
            if(s->endpoint) retire(s,&out);
            else reject(&out,"idle");
        } else if(job_fields(d,&value,&tag,&blob)) {
            activate(s);
            Envelope result;
            uint64_t pid;
            if(!transact(s->endpoint,reply,d,&result) || result.port ||
               !get_number(&result.dict,"pid",&pid) || pid!=s->pid ||
               !respond(in,&result.dict,s->endpoint)) finish(72);
            return 0;
        } else reject(&out,"bad job");
    }
    if(!respond(in,&out,0)) finish(73);
    return done;
}

__attribute__((noreturn)) void probe(void) {
    directory=allocate_port();
    reply=reply_port();
    if(!directory || !reply || bootstrap(reply,&directory,1)) finish(74);
    long client=spawn("/bin/client");
    for(;;) {
        Envelope in;
        if(!accept_dict(directory,&in)) finish(75);
        if(dispatch(&in)) break;
    }
    reap(client);
    if(catalog[0].starts!=2 || catalog[1].starts!=1) finish(76);
    LOG("manager reaped three on-demand workers");
    finish(0);
}
