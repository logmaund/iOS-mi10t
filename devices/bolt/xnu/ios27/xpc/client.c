#include "../mach/guest.h"
#include "channel.h"
#include "check_dictionary.h"

typedef struct { char name[24]; uint64_t pid; Port direct; } Found;
static Found plus,twice;
static Port directory,reply;
static uint64_t tag=0x8000000100000000ull;

static void begin(Dict *d,const char *op) {
    reset_dict(d);
    if(!put_text(d,"op",op)) finish(100);
}
static void error_is(Envelope *e,const char *reason) {
    if(e->port || e->dict.count!=2 || !is_bool(&e->dict,"ok",0) ||
       !is_text(&e->dict,"error",reason)) finish(101);
}

// Find providers by advertised operation. Subsequent jobs use the returned
// service names. Repeating the query also checks identity and launch counts.
static void discover(unsigned plus_starts,unsigned twice_starts) {
    unsigned seen=0;
    for(unsigned i=0;i<=2;i++) {
        Dict d;
        Envelope e;
        begin(&d,"list");
        if(!put_number(&d,"index",i) || !transact(directory,reply,&d,&e)) finish(102);
        if(i==2) {
            error_is(&e,"end");
            break;
        }
        Slice name;
        uint64_t pid,starts;
        if(e.port || !is_bool(&e.dict,"ok",1) || !get_field(&e.dict,"name",TEXT,&name) ||
           !name.len || name.len>=sizeof(plus.name) || !get_number(&e.dict,"pid",&pid) ||
           !get_number(&e.dict,"starts",&starts)) finish(103);
        Found *f;
        unsigned bit;
        if(is_text(&e.dict,"kind","add3")) { f=&plus; bit=1; }
        else if(is_text(&e.dict,"kind","double")) { f=&twice; bit=2; }
        else finish(104);
        if(seen&bit || starts!=(bit==1?plus_starts:twice_starts) || pid!=f->pid ||
           !is_bool(&e.dict,"running",!!pid) ||
           (f->name[0] && !is_text(&e.dict,"name",f->name))) finish(105);
        seen|=bit;
        dict_copy(f->name,name.data,name.len);
        f->name[name.len]=0;
    }
    if(seen!=3) finish(106);
}

static void job(Found *f,int direct,uint64_t input,uint64_t expected,unsigned count) {
    Dict d;
    Envelope e;
    uint8_t blob[]={0,0xff,(uint8_t)input,0,0x7f};
    uint64_t result,pid,echo,calls;
    Slice data;
    begin(&d,"run");
    if(!put_text(&d,"name",f->name) || !put_number(&d,"value",input) ||
       !put_number(&d,"tag",++tag) || !put_data(&d,"blob",blob,sizeof(blob)) ||
       !transact(direct?f->direct:directory,reply,&d,&e)) finish(107);
    if(!is_bool(&e.dict,"ok",1) || !get_number(&e.dict,"result",&result) || result!=expected ||
       !get_number(&e.dict,"tag",&echo) || echo!=tag ||
       !get_number(&e.dict,"calls",&calls) || calls!=count ||
       !get_number(&e.dict,"pid",&pid) || !pid || pid==my_pid() || (f->pid && f->pid!=pid) ||
       !get_field(&e.dict,"blob",DATA,&data) || data.len!=sizeof(blob) ||
       !equal_bytes(data.data,blob,data.len)) finish(108);
    if(direct) {
        if(e.port) finish(109);
    } else {
        if(!e.port || e.port==directory || (f->direct && f->direct!=e.port)) finish(110);
        if(f->direct && drop_send(f->direct)) finish(111);
        f->direct=e.port;
    }
    f->pid=pid;
}

static void stop(Found *f,unsigned count) {
    Dict d;
    Envelope e;
    uint64_t calls;
    begin(&d,"retire");
    if(!put_text(&d,"name",f->name) || drop_send(f->direct) ||
       !transact(directory,reply,&d,&e) || e.port || !is_bool(&e.dict,"ok",1) ||
       !get_number(&e.dict,"calls",&calls) || calls!=count) finish(112);
    f->pid=f->direct=0;
}

__attribute__((noreturn)) void probe(void) {
    check_dictionary();
    LOG("dictionary matches reference bytes and rejects invalid fields");
    reply=reply_port();
    if(!reply || bootstrap(reply,&directory,0)) finish(113);
    discover(0,0);
    LOG("discovered two idle services");
    Dict d;
    Envelope e;
    begin(&d,"run");
    if(!put_text(&d,"name",UNKNOWN_NAME) || !put_number(&d,"value",1) ||
       !put_number(&d,"tag",tag) || !put_data(&d,"blob","",0) ||
       !transact(directory,reply,&d,&e)) finish(114);
    error_is(&e,"unknown");
    begin(&d,"run");
    if(!put_text(&d,"name",plus.name) || !put_text(&d,"value","9") ||
       !put_number(&d,"tag",tag) || !put_data(&d,"blob","",0) ||
       !transact(directory,reply,&d,&e)) finish(115);
    error_is(&e,"bad job");
    discover(0,0);
    LOG("unknown name and wrong type caused zero launches");
    job(&plus,0,9,12,1);
    discover(1,0);
    // The same wrong-typed job must also fail over the direct channel.
    if(!transact(plus.direct,reply,&d,&e)) finish(119);
    error_is(&e,"bad job");
    job(&plus,1,12,15,2);
    job(&plus,0,15,18,3);
    discover(1,0);
    LOG("cold, direct and warm calls shared one Objective-C process");
    job(&twice,0,18,36,1);
    if(plus.pid==twice.pid) finish(116);
    discover(1,1);
    uint64_t old=plus.pid;
    stop(&plus,3);
    discover(1,1);
    job(&twice,1,36,72,2);
    LOG("scale stayed live while probe retired");
    job(&plus,0,72,75,1);
    if(plus.pid==old) finish(117);
    discover(2,1);
    LOG("fresh probe returned 75 with full tag and binary data");
    stop(&twice,2);
    stop(&plus,1);
    discover(2,1);
    begin(&d,"done");
    if(!transact(directory,reply,&d,&e) || e.port || !is_bool(&e.dict,"ok",1) ||
       drop_send(directory)) finish(118);
    finish(0);
}
