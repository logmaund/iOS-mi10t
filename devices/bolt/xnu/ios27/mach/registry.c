#include "guest.h"

static long spawn(char *program,int empty) {
    int child;
    long pid=syscall_fork(&child);
    if(pid<0) finish(60);
    if(child) {
        char *args[]={program,empty?"missing":NULL,empty==2?"scale":NULL,NULL}, *env[]={NULL};
        syscall6(59,(long)program,(long)args,(long)env,0,0,0); // execve
        finish(61);
    }
    return pid;
}
static void reap(long pid) {
    int status=0;
    if(syscall6(7,pid,(long)&status,0,0,0,0)!=pid || (status&255)) finish(62);
    if(status) finish(status>>8);
}

// Only the registry and its children share this test directory. Reported
// PIDs are consistency checks for these fixtures, not credentials.
typedef struct { Body key; Port endpoint; } Entry;
static Entry entries[2];

static Entry *find_entry(const char *name) {
    for(unsigned i=0;i<2;i++)
        if(entries[i].endpoint && same_name(entries[i].key.name,name)) return entries+i;
    return NULL;
}

static void remove_owner(long pid) {
    for(unsigned i=0;i<2;i++) {
        Entry *e=entries+i;
        if(e->endpoint && e->key.pid==pid) {
            if(drop_send(e->endpoint)) finish(86);
            e->endpoint=0;
            return;
        }
    }
    finish(87);
}

static uint32_t dispatch(Request *r) {
    Entry *entry=find_entry(r->body.name);
    uint32_t code=OK;
    Port result=0;
    if(r->id==PUBLISH && r->right) {
        if(entry) {
            if(entry->endpoint==r->right || drop_send(r->right)) finish(63);
            code=EXISTS;
        } else {
            for(unsigned i=0;i<2;i++) if(!entries[i].endpoint) {
                entry=entries+i;
                break;
            }
            if(!entry) finish(68);
            *entry=(Entry){r->body,r->right};
        }
    } else if(r->id==LOOKUP && !r->right) {
        if(entry) result=entry->endpoint;
        else code=MISSING;
    } else finish(64);
    if(answer(r,code,result?entry->key.pid:0,result)) finish(65);
    return code;
}

static void expect(Port directory,long pid,uint32_t operation,uint32_t serial,uint32_t code) {
    Request r;
    if(receive_request(directory,&r)) finish(70+serial);
    if(r.id!=operation || r.body.serial!=serial || r.body.pid!=pid || r.body.code) finish(66);
    if(dispatch(&r)!=code) finish(67);
}

__attribute__((noreturn)) void probe(void) {
    Port directory=allocate_port(),reply=reply_port();
    if(!directory || !reply) finish(80);
    int error=bootstrap(reply,&directory,1);
    if(error) finish(80+error);
    LOG("private bootstrap installed");
    long scale=spawn("/bin/scale",0);
    expect(directory,scale,PUBLISH,1,OK);
    LOG("registered org.darwin.scale");
    long previous=0;
    for(int i=0;i<2;i++) {
        long worker=spawn("/bin/worker",0);
        if(worker==previous) finish(85);
        previous=worker;
        expect(directory,worker,PUBLISH,1,OK);
        expect(directory,worker,PUBLISH,2,EXISTS);
        LOG("registered org.darwin.probe, duplicate declined");
        long client=spawn("/bin/client",0);
        expect(directory,client,LOOKUP,3,MISSING);
        expect(directory,client,LOOKUP,4,OK);
        expect(directory,client,LOOKUP,7,OK);
        LOG("near miss rejected, two send rights delivered");
        reap(client);
        reap(worker);
        LOG("direct replies 12, 24 and 40 verified");
        remove_owner(worker);
        long check=spawn("/bin/client",1);
        expect(directory,check,LOOKUP,4,MISSING);
        reap(check);
        LOG("lookup after exit returned missing");
    }
    reap(scale);
    remove_owner(scale);
    long check=spawn("/bin/client",2);
    expect(directory,check,LOOKUP,7,MISSING);
    reap(check);
    LOG("both names retired after two generations");
    // Process exit also releases the task bootstrap and reply port.
    finish(0);
}
