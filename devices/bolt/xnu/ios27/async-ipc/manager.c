#include "async.h"

enum { ADD, DOUBLE, SERVICES };
typedef struct {
    const char *name,*path;
    unsigned requires,starts;
    uint32_t pid;
    Port port;
} Service;
static Service services[SERVICES]={
    {SERVICE_NAME,"/bin/worker",1u<<DOUBLE,0,0,0},
    {SCALE_NAME,"/bin/scale",0,0,0,0}
};

typedef struct {
    Envelope request;
    uint64_t input,tag,scaled,result;
    Port pending;
    unsigned complete;
} Job;

static Job jobs[JOBS];
static Port directory,reply;
static uint32_t clients[CLIENTS];
static unsigned injected_failures;

static uint32_t spawn(const char *program,unsigned mode) {
    int child;
    long pid=syscall_fork(&child);
    if(pid<0) finish(40);
    if(child) {
        const char *args[]={program,mode?"fault":NULL,mode==2?"retry":NULL,NULL}, *env[]={NULL};
        syscall6(59,(long)program,(long)args,(long)env,0,0,0); // execve
        finish(41);
    }
    return pid;
}

static void reap(uint32_t pid,int signal) {
    int status=0;
    if(syscall6(7,pid,(long)&status,0,0,0,0)!=pid || (status&127)!=signal) finish(42);
    if(status>>8) finish(status>>8);
}

// Compute the whole launch order before starting a process. A missing
// dependency or a cycle leaves the catalog untouched.
static int plan(unsigned root,unsigned *order,unsigned *count) {
    unsigned needed=1u<<root,ready=0;
    *count=0;
    for(unsigned pass=0;pass<SERVICES;pass++)
        for(unsigned i=0;i<SERVICES;i++)
            if(needed&(1u<<i)) needed|=services[i].requires;
    while(ready!=needed) {
        unsigned before=ready;
        for(unsigned i=0;i<SERVICES;i++) {
            unsigned bit=1u<<i;
            if((needed&bit) && !(ready&bit) && !(services[i].requires&~ready)) {
                order[(*count)++]=i;
                ready|=bit;
            }
        }
        if(ready==before) return 0;
    }
    return 1;
}

static int can_stop(unsigned index) {
    for(unsigned i=0;i<SERVICES;i++)
        if(services[i].port && (services[i].requires&(1u<<index))) return 0;
    return 1;
}

static void ensure_started(unsigned root) {
    unsigned order[SERVICES],count;
    if(!plan(root,order,&count)) finish(43);
    for(unsigned n=0;n<count;n++) {
        unsigned i=order[n];
        Service *s=services+i;
        if(s->port) continue;
        unsigned fault=i==DOUBLE && s->starts<injected_failures ? s->starts+1 : 0;
        uint32_t pid=spawn(s->path,fault);
        Request r;
        if(!receive_request(directory,&r) && r.id==PUBLISH && r.body.serial==1 &&
           !r.body.code && r.right && r.body.pid==pid && pid!=s->pid &&
           chars(r.body.name)==chars(s->name) && equal_bytes(r.body.name,s->name,chars(s->name))) {
            s->port=r.right;
            s->pid=pid;
            s->starts++;
            if(answer(&r,OK,0,0)) finish(44);
        } else finish(45);
        if(i==DOUBLE) LOG("scale ready");
        else LOG("Objective-C worker ready");
    }
}

static void stop(unsigned index,unsigned expected) {
    Service *s=services+index;
    Dict d;
    Envelope out;
    uint64_t calls;
    reset_dict(&d);
    if(!can_stop(index) || !put_text(&d,"op","stop") ||
       !transact(s->port,reply,&d,&out) || out.port || !is_bool(&out.dict,"ok",1) ||
       !get_number(&out.dict,"calls",&calls) || calls!=expected) finish(46);
    reap(s->pid,0);
    if(drop_send(s->port)) finish(47);
    s->port=0;
}

static void receive_batch(void) {
    for(unsigned i=0;i<CLIENTS;i++) clients[i]=spawn("/bin/client",injected_failures==2);
    // No answer is sent until both independent clients have posted all jobs.
    for(unsigned i=0;i<JOBS;i++) {
        Job *j=jobs+i;
        j->complete=0;
        if(!accept_dict(directory,&j->request) ||
           !valid_job(&j->request.dict,"pipeline",&j->input,&j->tag)) finish(48);
        unsigned serial=j->request.serial;
        uint32_t pid=j->tag>>32;
        if(serial<1 || serial>PER_CLIENT || j->tag!=pack(serial,pid) ||
           (pid!=clients[0] && pid!=clients[1]) || j->input!=pid%100+serial) finish(49);
        for(unsigned k=0;k<i;k++) if(jobs[k].tag==j->tag) finish(50);
    }
    LOG("two clients and four outstanding jobs");
}

// Fan out a stage without blocking on each reply. Partial success is
// retained only for the pure arithmetic operations in this test.
static unsigned run_stage(unsigned index) {
    Service *s=services+index;
    unsigned sent=0,completed=0;
    for(unsigned i=0;i<JOBS;i++) {
        Job *j=jobs+i;
        if(j->complete) continue;
        Dict job;
        make_job(&job,s->name,index==DOUBLE?j->input:j->scaled,j->tag);
        j->pending=allocate_port();
        if(!j->pending) finish(51);
        submit(s->port,j->pending,i+1,&job);
        sent++;
    }
    for(unsigned i=0;i<JOBS;i++) {
        Job *j=jobs+i;
        if(!j->pending) continue;
        Envelope e;
        if(collect(j->pending,&e)==COMPLETE) {
            uint64_t value;
            if(e.serial!=i+1 || !get_number(&e.dict,"result",&value)) finish(52);
            verify_result(&e.dict,index==DOUBLE?2*j->input:j->scaled+3,j->tag,s->pid,++completed);
            if(index==DOUBLE) j->scaled=value;
            else j->result=value;
            j->complete=1;
        }
        if(drop_receive(j->pending)) finish(53);
        j->pending=0;
    }
    return sent-completed;
}

// Only an abandoned reply followed by confirmed provider death is
// recoverable. Other transport errors stop the test. One restart maximum.
static int process_batch(void) {
    ensure_started(ADD);
    if(can_stop(DOUBLE)) finish(54);
    uint32_t stable=services[ADD].pid;
    for(unsigned attempt=0;;attempt++) {
        unsigned lost=run_stage(DOUBLE);
        if(!lost) break;
        Service *failed=services+DOUBLE;
        reap(failed->pid,15);
        if(drop_send(failed->port) || lost!=JOBS-1) finish(55);
        failed->port=0;
        LOG("scale terminated, pending replies abandoned");
        if(attempt) return 0; // fail the batch before the dependent stage
        ensure_started(ADD);
    }
    if(stable!=services[ADD].pid || services[ADD].starts!=1) finish(56);
    if(services[DOUBLE].starts==2)
        LOG("one result retained, three jobs recovered, dependent PID stable");
    for(unsigned i=0;i<JOBS;i++) jobs[i].complete=0;
    if(run_stage(ADD)) finish(57);
    return 1;
}

static void deliver_batch(int ok) {
    for(unsigned serial=PER_CLIENT;serial;serial--) {
        for(unsigned i=0;i<JOBS;i++) {
            Job *j=jobs+i;
            if(j->request.serial!=serial) continue;
            Dict out;
            if(ok) {
                if(!j->complete) finish(58);
                result_dict(&out,j->result,j->tag,serial);
            } else {
                reset_dict(&out);
                if(!put_bool(&out,"ok",0) || !put_number(&out,"tag",j->tag) ||
                   !put_text(&out,"error","dependency unavailable")) finish(63);
            }
            if(!respond(&j->request,&out,0)) finish(64);
        }
    }
    for(unsigned i=0;i<CLIENTS;i++) reap(clients[i],0);
    LOG("both clients matched replies in order 2 then 1");
}

static void exercise(unsigned failures) {
    injected_failures=failures;
    for(unsigned i=0;i<SERVICES;i++) {
        if(services[i].port) finish(65);
        services[i].starts=0;
    }
    receive_batch();
    int ok=process_batch();
    if(ok!=(failures<2) || services[ADD].starts!=1 ||
       services[DOUBLE].starts!=(failures?2u:1u)) finish(66);
    deliver_batch(ok);
    stop(ADD,ok?JOBS:0);
    if(ok) stop(DOUBLE,failures?JOBS-1:JOBS);
    if(!ok) LOG("retry exhausted, four typed errors, zero dependent calls");
    else if(failures) LOG("reverse shutdown confirmed call counts 4 and 3");
    else LOG("clean batch after failure confirmed call counts 4 and 4");
}

__attribute__((noreturn)) void probe(void) {
    unsigned order[SERVICES],count;
    services[DOUBLE].requires=1u<<ADD;
    if(plan(ADD,order,&count)) finish(59);
    services[DOUBLE].requires=1u<<SERVICES;
    if(plan(ADD,order,&count)) finish(60);
    services[DOUBLE].requires=0;
    if(!plan(ADD,order,&count) || count!=2 || order[0]!=DOUBLE || order[1]!=ADD) finish(61);
    LOG("cycle and missing dependency rejected before launch");
    reply=reply_port();
    directory=allocate_port();
    if(!directory || !reply || bootstrap(reply,&directory,1)) finish(62);
    exercise(1);
    exercise(2);
    exercise(0);
    finish(0);
}
