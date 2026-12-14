// Freestanding ARM64 test for the archived Razer kernel and the QEMU kernel.
#include "init.h"
#include "../dynprobe/xnu_wait.h"
#include "jobs.h"

__asm__(".globl _start\n_start:\n\tmov x0, sp\n\tand sp, x0, #-16\n\tb _probe\n");
extern void prepare_tokens(void);
extern void perform_job(unsigned lane,unsigned number,unsigned first);
extern unsigned read_total(void);
static long output;
#define PRINT(s) syscall6(SYS_write,output,(long)(s "\n"),sizeof(s),0,0,0)
__attribute__((noreturn)) void fail(int code) {
    syscall6(SYS_exit,code,0,0,0,0,0);
    __builtin_unreachable();
}

static long thread_id(void) {
    long id=syscall6(self_id,0,0,0,0,0,0);
    if(id<=0) fail(103);
    return id;
}
static long allocate(long length) {
    long base=syscall6(197,0,length,3,0x1002,-1,0);
    if(base<=0 || base%page) fail(104);
    return base;
}
static void wait_for(unsigned *word,unsigned value) {
    if(!await_phase(word,value)) fail(105);
}
static void lock(unsigned *gate) {
    for(unsigned i=0;i<2000;i++) {
        if(!__atomic_exchange_n(gate,1,__ATOMIC_ACQUIRE)) return;
        syscall6(wait_call,compare_wait,(long)gate,1,5000,0,0);
    }
    fail(106);
}
static void unlock(unsigned *gate) {
    publish(gate,0);
}

#include "monitors.h"
#include "tls.h"

typedef struct {
    long stack,id,storage;
    unsigned lane,wave,posted,completed,ready,done;
} Worker;
static Worker workers[2];

__attribute__((noreturn)) static void entry(long memory,long port,long fn,Worker *w) {
    (void)fn;
    if((w!=workers && w!=workers+1) || memory!=w->stack+4*page) fail(107);
    w->id=thread_id();
    publish(&w->ready,1);
    for(unsigned job=1;;job++) {
        wait_for(&w->posted,job);
        if(job==per_worker+1) break;
        Record *r=current_record();
        if(job==1) {
            if(r->owner || r->jobs || r->sum || r->tag || r->magic!=0x574f524b) fail(108);
            w->storage=(long)r;
            r->owner=w->id;
            r->tag=1+w->wave*2+w->lane;
        }
        if((long)r!=w->storage || r->owner!=thread_id() || r->jobs!=job-1 ||
           r->tag!=1+w->wave*2+w->lane) fail(109);
        perform_job(w->lane,job,w->wave%2);
        r->jobs++;
        r->sum+=r->tag*job;
        publish(&w->completed,job);
    }
    finish_storage();
    publish(&w->done,1);
    syscall6(terminate_call,w->stack,stack_size,port,0,0,0);
    fail(110);
}

// The worker publishes done just before termination. Wait for XNU to drop
// each previously mapped page without dereferencing the former mapping.
static void unmapped(long address,unsigned *done) {
    for(unsigned tries=0;tries<200;tries++) {
        long rc=syscall6(74,address,page,3,0,0,0);
        if(rc==-12) return; // ENOMEM
        if(rc) fail(111);
        syscall6(wait_call,compare_wait,(long)done,1,1000,0,0);
    }
    fail(112);
}

static void run_wave(unsigned wave) {
    holding=blocked=0;
    for(unsigned i=0;i<2;i++) {
        Worker *w=&workers[i];
        w->lane=i;
        w->wave=wave;
        w->posted=w->completed=w->ready=w->done=0;
        w->storage=0;
        w->stack=allocate(stack_size);
        long top=w->stack+4*page;
        if(syscall6(create_call,(long)entry,(long)w,top,top,custom_stack,0)<0) fail(113);
        wait_for(&w->ready,1);
    }
    if(workers[0].id==workers[1].id || active || allocations!=2*wave) fail(114);
    for(unsigned job=1;job<=per_worker;job++) {
        for(unsigned i=0;i<2;i++) publish(&workers[i].posted,job);
        for(unsigned i=0;i<2;i++) wait_for(&workers[i].completed,job);
        if(!workers[0].storage || workers[0].storage==workers[1].storage ||
           allocations!=2*(wave+1)) fail(115);
    }
    for(unsigned i=0;i<2;i++) publish(&workers[i].posted,per_worker+1);
    for(unsigned i=0;i<2;i++) {
        Worker *w=workers+i;
        wait_for(&w->done,1);
        unmapped(w->storage,&w->done);
        for(unsigned offset=0;offset<stack_size;offset+=page)
            unmapped(w->stack+offset,&w->done);
    }
    if(active || destructions!=allocations || freed!=allocations || !blocked ||
       rejected!=wave+1 || monitors[0].depth || monitors[1].depth) fail(116);
}

__attribute__((noreturn)) void probe(void) {
    output=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    if(output<0 || syscall6(register_call,(long)entry,0,0,0,0,0)<0) fail(117);
    prepare_tokens();
    for(unsigned wave=0;wave<waves;wave++) run_wave(wave);
    PRINT("WORK two workers per wave 128 jobs four thread lifetimes");
    PRINT("WORK four lazy TLS allocations four destructors all pages reclaimed");
    if(monitors[0].entries!=waves*(2*increments*per_worker*2+3) ||
       monitors[1].entries!=waves || monitors[0].owner || monitors[1].owner) fail(118);
    PRINT("WORK recursive entry independent locks foreign unlock rejected early return");
    if(read_total()!=waves*2*per_worker*increments) {
        if(read_total()==1023) PRINT("WORK rejected short count 1023");
        fail(119);
    }
    PRINT("WORK 1024 synchronized increments");
    syscall6(SYS_exit,0,0,0,0,0,0);
    __builtin_unreachable();
}
