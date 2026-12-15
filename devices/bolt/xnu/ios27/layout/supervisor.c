// This process has no cache mappings. Each worker starts from a new exec.
#include "reuse.h"
__asm__(".globl _start\n_start:\n\tmov x0, sp\n\tand sp, x0, #-16\n\tb _supervise\n");
enum { WAIT4=7, EXECVE=59, DUP2=90, MOUNT=167 };
typedef struct { int pid,control,report; } Worker;
static Snapshot first,second;
static long console_fd;

__attribute__((noreturn)) static void finish(int status) {
    syscall6(SYS_exit,status,0,0,0,0,0);
    __builtin_unreachable();
}
#define LOG(s) do { if(!fd_transfer(console_fd,"REUSE " s "\n",sizeof("REUSE " s),1)) finish(90); } while(0)
#ifdef LAB_RPC
#include "rpc_directory.h"
#ifdef LAB_REGISTRY
#include "bootstrap_directory.h"
#endif
#endif
static void drop(int fd) {
    if(syscall6(SYS_close,fd,0,0,0,0,0)) finish(91);
}

static Worker launch(Worker *other,Snapshot *view) {
    int control[2],report[2],child;
    if(syscall_pipe(control) || syscall_pipe(report)) finish(92);
    if(control[0]>=CONTROL || control[1]>=CONTROL || report[0]>=CONTROL || report[1]>=CONTROL) finish(93);
    long pid=syscall_fork(&child);
    if(pid<0) finish(94);
    if(child) {
        if(other) { drop(other->control); drop(other->report); }
        if(syscall6(DUP2,control[0],CONTROL,0,0,0,0)!=CONTROL ||
           syscall6(DUP2,report[1],REPORT,0,0,0,0)!=REPORT) finish(95);
        drop(control[0]); drop(control[1]); drop(report[0]); drop(report[1]);
        drop(console_fd);
        char *args[]={"/bin/linked",NULL}, *env[]={NULL};
        syscall6(EXECVE,(long)args[0],(long)args,(long)env,0,0,0);
        finish(96);
    }
    drop(control[0]); drop(report[1]);
#ifdef LAB_WORKSPACE
    // Only the fresh launch owns the panel. The two concurrent clients
    // exercise the same scene and event paths offscreen.
    static unsigned launches;
    uint64_t display=++launches==3;
    if(!fd_transfer(control[1],&display,sizeof(display),1)) finish(105);
#endif
#ifdef LAB_RPC
    // Cache startup can outlast the Mach receive timeout. Start the
    // directory wait only once this client has its event source installed.
    uint64_t ready;
    if(!fd_transfer(report[0],&ready,sizeof(ready),0) || ready!=pack(LOOKUP,pid)) finish(128);
    serve_lookups(pid);
#ifdef LAB_REGISTRY
    bs_directory(pid);
#endif
#endif
    if(!pid || (other && other->pid==pid) || !fd_transfer(report[0],view,sizeof(*view),0) ||
       view->pid!=(uint64_t)pid) finish(97);
    return (Worker){pid,control[1],report[0]};
}

static int same_files(const Snapshot *a,const Snapshot *b) {
    int seen[78]={0};
    uint64_t end=CACHE_HINT;
    for(unsigned i=0;i<REGION_COUNT;i++) {
        const Backing *x=a->maps+i,*y=b->maps+i;
        if((!i && x->address!=CACHE_HINT) || x->address<end || !x->length ||
           x->address+x->length<=x->address || x->file>=78 || !x->inode ||
           x->address!=y->address || x->length!=y->length || x->offset!=y->offset ||
           x->file!=y->file || x->inode!=y->inode || x->device!=y->device) return 0;
        end=x->address+x->length;
        seen[x->file]=1;
    }
    for(unsigned i=0;i<78;i++) if(!seen[i]) return 0;
    return 1;
}

static void resume_and_wait(Worker w) {
    uint64_t ack=w.pid;
    if(!fd_transfer(w.control,&ack,sizeof(ack),1)) finish(98);
    drop(w.control);
    int status;
    if(syscall6(WAIT4,w.pid,(long)&status,0,0,0,0)!=w.pid || status!=(CLIENT_RESULT<<8)) finish(99);
    char extra;
    if(syscall6(SYS_read,w.report,(long)&extra,1,0,0,0)) finish(100);
    drop(w.report);
}

__attribute__((noreturn)) void supervise(void) {
    console_fd=syscall6(SYS_open,(long)"/dev/console",O_WRONLY|0x20000,0,0,0,0);
    if(console_fd<0 || console_fd>=CONTROL ||
       syscall6(MOUNT,(long)"apfs",(long)"/mnt",1,(long)"/dev/rvblk0",0,0)) finish(101);
    LOG("mounted 24A446 read only");
#ifdef LAB_RPC
    open_directory();
#endif
    Worker a=launch(NULL,&first);
    LOG("first exec ready");
    Worker b=launch(&a,&second);
    if(!same_files(&first,&second)) finish(102);
    // Exercise mismatch rejection before releasing either client.
    second.maps[REGION_COUNT-1].offset^=16384;
    if(same_files(&first,&second)) finish(103);
    second.maps[REGION_COUNT-1].offset^=16384;
    LOG("two live execs agree on 103 mappings from 78 files, offset mismatch rejected");
    resume_and_wait(a);
    LOG("first exited 57, resuming second");
    resume_and_wait(b);
    LOG("second exited 57, restarting alone");
    Worker c=launch(NULL,&second);
    if(c.pid==a.pid || c.pid==b.pid || !same_files(&first,&second)) finish(104);
    resume_and_wait(c);
    LOG("fresh exec matched after teardown and exited 57");
#ifdef LAB_RPC
    if(drop_receive(directory)) finish(127);
#ifdef LAB_REGISTRY
    LOG("15 providers reaped and directory closed");
#elif defined(LAB_ENDPOINTS)
    LOG("12 providers reaped and directory closed");
#else
    LOG("three service pairs reaped and directory closed");
#endif
#endif
    finish(0);
}
