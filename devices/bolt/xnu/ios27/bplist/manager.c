#include "../xpc/lifecycle.h"
#include "overrides.h"

static Service jobs[]={{SERVICE_NAME,"add3","/bin/worker",0,0,0},
                       {SCALE_NAME,"double","/bin/scale",0,0,0}};
static Policy policies[2];

static unsigned read_file(const char *path,uint8_t *buf,unsigned capacity) {
    long fd=syscall6(SYS_open,(long)path,0,0,0,0,0);
    if(fd<0) finish(20);
    unsigned n=0;
    while(n<capacity) {
        long got=syscall6(SYS_read,fd,(long)(buf+n),capacity-n,0,0,0);
        if(got<0) finish(21);
        if(!got) break;
        n+=got;
    }
    if(n==capacity || syscall6(SYS_close,fd,0,0,0,0,0)) finish(22);
    return n;
}

static void record(const char *prefix,const uint8_t *bytes,unsigned n) {
    char line[320];
    unsigned at=chars(prefix);
    if(n>MAX_STATE || at+2*n+1>sizeof(line)) finish(23);
    dict_copy(line,prefix,at);
    for(unsigned i=0;i<n;i++) {
        line[at++]="0123456789abcdef"[bytes[i]>>4];
        line[at++]="0123456789abcdef"[bytes[i]&15];
    }
    line[at++]='\n';
    log_line(line,at);
}

static void load(void) {
    if(syscall6(167,(long)"apfs",(long)"/mnt",1,(long)"/dev/rvblk0",0,0)) finish(24);
    uint8_t buf[2049];
    for(unsigned i=0;i<2;i++) {
        unsigned n=read_file(i?"/mnt/scale.plist":"/mnt/probe.plist",buf,sizeof(buf));
        Service *s=jobs+i;
        Policy test;
        if(!parse_policy(buf,n,s->name,s->program,policies+i) ||
           parse_policy(buf,n-1,s->name,s->program,&test) ||
           parse_policy(buf,n,jobs[1-i].name,s->program,&test)) finish(25);
        buf[0]='x';
        if(parse_policy(buf,n,s->name,s->program,&test)) finish(26);
    }
    LOG("binary jobs validated, invalid inputs rejected");
    unsigned n=read_file("/mnt/disabled.plist",buf,MAX_STATE);
    if(!read_disabled(buf,n,policies) || policies[0].disabled==policies[1].disabled) finish(27);
    record("IPC READ ",buf,n);
}

static void save(const Request *r) {
    if(r->id!=SAVE_DISABLED || r->right || r->body.value!=1 ||
       !same_name(r->body.name,(Body){.name=SERVICE_NAME}.name)) finish(28);
    if(syscall6(167,(long)"ramfs",(long)"/tmp",0,(long)"ramfs",0,0)) finish(29);
    uint8_t encoded[MAX_STATE],saved[MAX_STATE];
    unsigned size=encode_disabled(encoded,r->body.value);
    const char *path="/tmp/disabled.plist";
    long fd=syscall6(SYS_open,(long)path,O_WRONLY|0x200|0x400,0600,0,0,0);
    if(!size || fd<0 || syscall6(SYS_write,fd,(long)encoded,size,0,0,0)!=size ||
       syscall6(SYS_close,fd,0,0,0,0,0)) finish(30);
    Policy check[2];
    if(read_file(path,saved,sizeof(saved))!=size || !equal_bytes(encoded,saved,size) ||
       !read_disabled(saved,size,check) || !check[0].disabled || check[1].disabled) finish(31);
    record("IPC SAVE ",saved,size);
}

static int64_t clock_us(void) {
    int64_t tv[2]={0,0};
    if(syscall6(SYS_gettimeofday,(long)tv,0,0,0,0,0)) finish(32);
    return tv[0]*1000000+(int32_t)tv[1];
}
static int should_restart(const Policy *p,int status) {
    return !p->disabled && p->on_success==(status==0);
}
static void test_policy(unsigned index) {
    Service *s=jobs+index;
    Policy *p=policies+index;
    if(!p->load || p->disabled) finish(33);
    int64_t start=clock_us(),period=1000000ll*p->interval;
    activate(s);
    LOG("initial registration");
    uint32_t old=s->pid;
    int status=0;
    if(syscall6(37,old,15,1,0,0,0) || syscall6(7,old,(long)&status,0,0,0,0)!=old ||
       status!=15 || drop_send(s->endpoint)) finish(34);
    s->pid=s->endpoint=0;
    if(!should_restart(p,status)) finish(35);
    // A minimum interval between launches. Sleep only for the remainder.
    int slept=0;
    int64_t elapsed;
    while((elapsed=clock_us()-start)<period) {
        if(elapsed<0 || ++slept>4) finish(36);
        long left=period-elapsed,tv[]={left/1000000,left%1000000};
        if(syscall6(93,0,0,0,0,(long)tv,0)) finish(37);
    }
    if(!slept || elapsed>period+3000000) finish(38);
    char line[]="IPC elapsed_us 00000000\n";
    for(unsigned i=0;i<8;i++) {
        line[sizeof(line)-3-i]='0'+elapsed%10;
        elapsed/=10;
    }
    log_line(line,sizeof(line)-1);
    activate(s);
    if(s->pid==old || s->starts!=2) finish(39);
    LOG("abnormal exit restarted after throttle");
}

__attribute__((noreturn)) void probe(void) {
    load();
    directory=allocate_port();
    reply=reply_port();
    if(!directory || !reply || bootstrap(reply,&directory,1)) finish(40);
    unsigned active=policies[0].disabled;
    test_policy(active);
    long client=spawn("/bin/client");
    for(unsigned i=0;i<2;i++) {
        Request r;
        Body key={0};
        dict_copy(key.name,jobs[i].name,chars(jobs[i].name)+1);
        if(receive_request(directory,&r) || r.id!=LOOKUP || r.right ||
           r.body.pid!=client || !same_name(r.body.name,key.name)) finish(41);
        if(policies[i].disabled) {
            if(jobs[i].starts || answer(&r,MISSING,0,0)) finish(42);
        } else if(answer(&r,OK,jobs[i].pid,jobs[i].endpoint)) finish(43);
    }
    if(!active) {
        Request r;
        if(receive_request(directory,&r) || r.body.pid!=client) finish(44);
        save(&r);
        if(answer(&r,OK,0,0)) finish(45);
    }
    reap(client);
    Dict out;
    uint64_t calls;
    reset_dict(&out);
    retire(jobs+active,&out);
    if(!get_number(&out,"calls",&calls) || calls!=1 || should_restart(policies+active,0)) finish(46);
    LOG("clean exit left service stopped");
    finish(0);
}
