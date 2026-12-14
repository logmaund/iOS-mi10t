#include "../xpc/lifecycle.h"
#include "plist.h"

static const char *const paths[]={
    "/mnt/probe.plist","/mnt/scale.plist","/mnt/idle.plist"
};
#define COUNT (sizeof(paths)/sizeof(paths[0]))
static Job jobs[COUNT];
static Service services[COUNT];

static void load_catalog(void) {
    if(syscall6(167,(long)"apfs",(long)"/mnt",1,(long)"/dev/rvblk0",0,0)) finish(30);
    uint32_t hash=2166136261u;
    for(unsigned i=0;i<COUNT;i++) {
        char bytes[2049];
        unsigned n=0;
        long fd=syscall6(SYS_open,(long)paths[i],0,0,0,0,0);
        if(fd<0) finish(31);
        while(n<sizeof(bytes)) {
            long got=syscall6(SYS_read,fd,(long)(bytes+n),sizeof(bytes)-n,0,0,0);
            if(got<0) finish(32);
            if(!got) break;
            n+=got;
        }
        if(syscall6(SYS_close,fd,0,0,0,0,0) || n==sizeof(bytes) ||
           !parse_job(bytes,n,jobs+i)) finish(33);
        for(unsigned j=0;j<i;j++) if(!distinct(jobs+i,jobs+j)) finish(34);
        for(unsigned j=0;j<n;j++) hash=(hash^(uint8_t)bytes[j])*16777619u;
        services[i].name=jobs[i].service;
        services[i].program=jobs[i].program;
    }
    char line[]="IPC APFS catalog 00000000\n";
    for(unsigned i=0;i<8;i++) line[sizeof(line)-3-i]="0123456789abcdef"[(hash>>(4*i))&15];
    log_line(line,sizeof(line)-1);
}

static void controls(void) {
#define BEGIN "<plist version=\"1.0\"><dict><key>Label</key><string>test</string>" \
    "<key>ProgramArguments</key><array><string>/bin/scale</string></array>" \
    "<key>MachServices</key><dict><key>test.port</key><true/></dict>"
#define END "</dict></plist>"
#define PARSE(s) parse_job(s,sizeof(s)-1,&tmp)
    Job tmp;
    if(!PARSE(BEGIN END) || tmp.disabled || tmp.keep_alive || tmp.at_load ||
       distinct(&tmp,&tmp) || PARSE(BEGIN "<key>Disabled</key><string>true</string>" END) ||
       PARSE(BEGIN "<key>Label</key><string>again</string>" END) ||
       PARSE(BEGIN "<key>Unsupported</key><false/>" END) ||
       PARSE(BEGIN) || PARSE(BEGIN END "extra")) finish(35);
    LOG("plist defaults and rejection checks passed");
#undef BEGIN
#undef END
#undef PARSE
}

// Exercise a single unexpected exit for each service launched before lookup.
// A test shutdown below always suppresses restart.
static void exercise_exit(unsigned i) {
    Service *s=services+i;
    uint32_t old=s->pid;
    int status=0;
    if(!old || syscall6(37,old,15,1,0,0,0) ||
       syscall6(7,old,(long)&status,0,0,0,0)!=old || status!=15 ||
       drop_send(s->endpoint)) finish(36);
    s->pid=s->endpoint=0;
    if(jobs[i].keep_alive) {
        activate(s);
        if(s->pid==old || !s->endpoint) finish(37);
        LOG("KeepAlive restored service before lookup");
    } else LOG("RunAtLoad left service idle after exit");
}

static void lookup(void) {
    Request r;
    if(receive_request(directory,&r) || r.id!=LOOKUP || r.right) finish(38);
    for(unsigned i=0;i<COUNT;i++) {
        Service *s=services+i;
        if(!identical(r.body.name,s->name)) continue;
        if(jobs[i].disabled) {
            if(s->starts) finish(39);
            LOG("Disabled blocked startup and lookup");
            break;
        }
        if(!s->endpoint) {
            activate(s);
            LOG("lookup started idle service");
        } else LOG("lookup reused active service");
        if(answer(&r,OK,s->pid,s->endpoint)) finish(40);
        return;
    }
    if(answer(&r,MISSING,0,0)) finish(41);
}

__attribute__((noreturn)) void probe(void) {
    controls();
    load_catalog();
    directory=allocate_port();
    reply=reply_port();
    if(!directory || !reply || bootstrap(reply,&directory,1)) finish(42);
    for(unsigned i=0;i<COUNT;i++) {
        Job *j=jobs+i;
        if(j->disabled || !(j->at_load || j->keep_alive)) continue;
        activate(services+i);
        if(identical(j->service,SERVICE_NAME)) LOG("startup probe");
        else LOG("startup scale");
    }
    for(unsigned i=0;i<COUNT;i++) if(services[i].endpoint) exercise_exit(i);
    long client=spawn("/bin/client");
    for(unsigned i=0;i<COUNT;i++) lookup();
    reap(client);
    for(unsigned i=0;i<COUNT;i++) {
        Service *s=services+i;
        if(jobs[i].disabled) {
            if(s->endpoint || s->starts) finish(43);
            continue;
        }
        if(!s->endpoint || s->starts!=1u+(jobs[i].at_load || jobs[i].keep_alive)) finish(44);
        Dict out;
        uint64_t calls;
        reset_dict(&out);
        retire(s,&out);
        if(!get_number(&out,"calls",&calls) || calls!=1) finish(45);
    }
    LOG("client verified 12 and 18, services stopped");
    finish(0);
}
