// A QEMU guest process. Only the supervisor is started by the test shell.
#include "init.h"
#include "protocol.h"

__asm__(".globl _start\n_start:\n\tmov x0, sp\n\tand sp, x0, #-16\n\tb _probe\n");

enum { WAIT4=7, EXECVE=59, DUP2=90, KQUEUE=362, KEVENT=363 };
enum { PROC=-5, ADD=1, ONESHOT=16, EVENT_ERROR=0x4000 };
#define EXIT_FLAGS (0x80000000u | 0x04000000u) // NOTE_EXIT | NOTE_EXITSTATUS
typedef struct {
    uint64_t ident;
    int16_t filter;
    uint16_t flags;
    uint32_t fflags;
    int64_t data;
    uint64_t udata;
} __attribute__((packed,aligned(4))) Event;
_Static_assert(sizeof(Event)==32,"Darwin kevent");

static long output;
__attribute__((noreturn)) static void finish(int status) {
    syscall6(SYS_exit,status,0,0,0,0,0);
    __builtin_unreachable();
}
#define LOG(s) do { if(syscall6(SYS_write,output,(long)("JOB " s "\n"),sizeof("JOB " s),0,0,0)!=sizeof("JOB " s)) finish(90); } while(0)
static void close_fd(int fd) {
    if(syscall6(SYS_close,fd,0,0,0,0,0)) finish(91);
}

static int last_pid;
static int attempt(Request job) {
    int jobs[2],answers[2],child;
    if(syscall_pipe(jobs) || syscall_pipe(answers)) finish(92);
    // Fail if the fixed child slots would overlap an original descriptor.
    if(jobs[0]>=INPUT || jobs[1]>=INPUT || answers[0]>=INPUT || answers[1]>=INPUT) finish(93);
    long pid=syscall_fork(&child);
    if(pid<0) finish(94);
    if(child) {
        if(syscall6(DUP2,jobs[0],INPUT,0,0,0,0)!=INPUT ||
           syscall6(DUP2,answers[1],OUTPUT,0,0,0,0)!=OUTPUT) finish(95);
        close_fd(jobs[0]); close_fd(jobs[1]);
        close_fd(answers[0]); close_fd(answers[1]);
        close_fd(output);
        char *args[]={"/bin/worker",NULL}, *env[]={NULL};
        syscall6(EXECVE,(long)args[0],(long)args,(long)env,0,0,0);
        finish(96);
    }
    if(!pid || pid==last_pid) finish(97);
    last_pid=pid;
    close_fd(jobs[0]); close_fd(answers[1]);
    // The worker cannot complete until the parent sends a request.
    long queue=syscall6(KQUEUE,0,0,0,0,0,0);
    Event watch={.ident=pid,.filter=PROC,.flags=ADD|ONESHOT,.fflags=EXIT_FLAGS};
    if(queue<0 || syscall6(KEVENT,queue,(long)&watch,1,0,0,0)) finish(98);
    // Keep process notifications separate. An early child exit can make
    // both queues readable, with no ordering guarantee between them.
    long reads=syscall6(KQUEUE,0,0,0,0,0,0);
    Event readable={.ident=answers[0],.filter=-1,.flags=ADD}; // EVFILT_READ
    if(reads<0 || syscall6(KEVENT,reads,(long)&readable,1,0,0,0)) finish(109);
    long timeout[]={5,0};
    int replies=0;
    for(;replies<2;replies++) {
        if(syscall6(SYS_write,jobs[1],(long)&job,sizeof(job),0,0,0)!=sizeof(job)) finish(99);
        Event response;
        if(syscall6(KEVENT,reads,0,0,(long)&response,1,(long)timeout)!=1 ||
           response.ident!=readable.ident || response.filter!=readable.filter ||
           response.flags&EVENT_ERROR) finish(110);
        Reply reply;
        long n=syscall6(SYS_read,answers[0],(long)&reply,sizeof(reply),0,0,0);
        if(!n) break;
        if(n!=sizeof(reply) || reply.pid!=pid || reply.sequence!=job.sequence ||
           reply.result!=job.argument+3) finish(103);
        job.sequence++;
        job.argument=reply.result+25;
    }
    close_fd(reads);
    close_fd(jobs[1]);
    Event event;
    if(syscall6(KEVENT,queue,0,0,(long)&event,1,(long)timeout)!=1) finish(100);
    close_fd(queue);
    if(event.ident!=(uint64_t)pid || event.filter!=PROC || event.flags&EVENT_ERROR ||
       (event.fflags&EXIT_FLAGS)!=EXIT_FLAGS) finish(101);
    int status;
    if(syscall6(WAIT4,pid,(long)&status,0,0,0,0)!=pid || status!=event.data || (status&255)) finish(102);
    if(replies!=(status ? 0 : 2)) finish(111);
    char extra;
    if(syscall6(SYS_read,answers[0],(long)&extra,1,0,0,0)!=0) finish(104);
    close_fd(answers[0]);
    return status>>8;
}

static int run_job(unsigned operation,unsigned sequence,unsigned failures) {
    Request job={operation,sequence,9,0,failures};
    int status=attempt(job);
    if(status!=TEMPORARY) return status;
    LOG("exit 75 confirmed, retrying once");
    job.attempt++;
    return attempt(job);
}

__attribute__((noreturn)) void probe(void) {
    output=syscall6(SYS_open,(long)"/dev/console",O_WRONLY|0x20000,0,0,0,0);
    if(output<0 || output>=INPUT) finish(105);
    LOG("start");
    if(run_job(PROBE,71,1)!=0) finish(106);
    LOG("one new process returned 12 and 40");
    if(run_job(99,81,0)!=INVALID) finish(107);
    LOG("exit 64 confirmed, no retry");
    if(run_job(PROBE,91,2)!=TEMPORARY) finish(108);
    LOG("retry limit reached");
    LOG("five child exit events matched wait4");
    finish(0);
}
