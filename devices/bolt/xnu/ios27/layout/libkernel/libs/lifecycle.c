// Compile the pinned key and lifecycle routines together to share the thread list.
#include "pthread_tsd.c"
#include "../../../dynprobe/xnu_wait.h"
#include <sys/ulock.h>

enum { PAGE=16384, STACK=4*PAGE, MAPPING=STACK+PAGE };
_Static_assert(sizeof(LabThread)<PAGE,"thread record must fit its own page");
static LabThread *initial;
static int _pthread_count,__is_threaded;
static unsigned waiting, reject_create;
static uintptr_t rolled_back;
static __attribute__((noreturn)) void stop(int line) {
    say("LIBKERNEL lifecycle failure "); say_number(line); say("\n");
    syscall6(SYS_exit,237,0,0,0,0,0);
    __builtin_unreachable();
}
#define CHECK(x) do { if(!(x)) stop(__LINE__); } while(0)
#define PTHREAD_DEBUG_ASSERT(x) CHECK(x)
#define PTHREAD_INTERNAL_CRASH(code,msg) stop(__LINE__)
#define PTHREAD_T_OFFSET 0
#define _PTHREAD_CANCEL_STATE_MASK 1
#define _PTHREAD_CANCEL_TYPE_MASK 2
#define _PTHREAD_CANCEL_PENDING 16
#define _PTHREAD_CANCEL_EXITING 32
#define PTHREAD_CANCEL_ENABLE 1
#define PTHREAD_CANCEL_DISABLE 0
#define PTHREAD_CANCEL_DEFERRED 2
#define PTHREAD_CANCELED ((void *)1)
#define os_atomic_load(p,order) __atomic_load_n((p),__ATOMIC_##order)
#define __ATOMIC_seq_cst __ATOMIC_SEQ_CST
#define __ATOMIC_acquire __ATOMIC_ACQUIRE
#define os_atomic_rmw_loop(p,old,next,order,body) do { \
    (old)=__atomic_load_n((p),__ATOMIC_RELAXED); \
    do body while(!__atomic_compare_exchange_n((p),&(old),(next),0,__ATOMIC_RELAXED,__ATOMIC_RELAXED)); \
} while(0)
#undef _pthread_lock_lock
#undef _pthread_lock_unlock
#define _pthread_lock_lock(l,...) lab_lock(l)
#define _pthread_lock_unlock(l,...) lab_unlock(l)
#define _pthread_tsd_slot(t,key) ((mach_port_t)(uintptr_t)(t)->tsd[__TSD_##key])
#define _pthread_mach_thread_self_direct() _pthread_tsd_slot(pthread_self(),MACH_THREAD_SELF)
#define main_thread() initial
#define _pthread_current_stack_address() __builtin_frame_address(0)
#define pthread_get_stacksize_np(t) STACK
#define _pthread_introspection_thread_create(t) ((void)0)
#define _pthread_introspection_thread_start(t) ((void)0)
#define _pthread_introspection_thread_terminate(t) ((void)0)
#define _pthread_introspection_thread_destroy(t) ((void)0)
#define _pthread_dealloc_special_reply_port(t) CHECK((t)!=initial)
#define _pthread_dealloc_reply_port(t) CHECK(!(t)->tsd[__TSD_MIG_REPLY])
#define _pthread_markcancel_if_canceled(t,k) CHECK(!_pthread_is_canceled(t))
#define _pthread_set_self_internal(t) CHECK(pthread_self()==(t))
#define __disable_threadsignal(v) CHECK(!syscall6(331,v,0,0,0,0,0))
#define exitf(v) stop(__LINE__)
// Unsupported paths fail immediately. Only library-owned stacks and default
// scheduling are offered. No custom-stack semaphore or cancellation requests.
#define os_get_cached_semaphore() (stop(__LINE__),0)
#define os_put_cached_semaphore(s) CHECK(!(s))
#define __semwait_signal_nocancel(...) (stop(__LINE__),0)
struct sched_param { int sched_priority; };
#define _pthread_attr_get_schedparam(...) stop(__LINE__)
#define _PTHREAD_ATTR_SIG 1
#define pthread_attr_t LabAttr
typedef struct { int sig,schedset,policy,qosclass; } LabAttr;
static const LabAttr _pthread_attr_default={.sig=_PTHREAD_ATTR_SIG};
typedef enum { PTHREAD_CONFORM_UNIX03_NOCANCEL, PTHREAD_CONFORM_UNIX03_CANCELABLE } pthread_conformance_t;
typedef struct pthread_join_context_s {
    LabThread *waiter;
    void **value_ptr;
    mach_port_t kport;
    semaphore_t custom_stack_sema;
    bool detached;
} pthread_join_context_s,*pthread_join_context_t;

static bool _pthread_validate_thread_and_list_lock(LabThread *t) {
    lab_lock(&_pthread_list_lock);
    LabThread *p;
    TAILQ_FOREACH(p,&__pthread_head,tl_plist) if(p==t) return true;
    lab_unlock(&_pthread_list_lock);
    return false;
}

static LabThread *_pthread_allocate(const LabAttr *a,void **stack,bool from_mach) {
    CHECK(!from_mach && a==&_pthread_attr_default);
    long base=syscall6(197,0,MAPPING,3,0x1002,-1,0);
    if(base<=0) return NULL;
    LabThread *t=(void *)(base+STACK);
    t->freeaddr=(void *)base;
    t->freesize=MAPPING;
    t->stackaddr=(uintptr_t)t; *stack=t;
    t->signature=(uintptr_t)t;
    t->tsd[__TSD_THREAD_SELF]=t;
    t->tl_joinable=true;
    t->cancel_state=PTHREAD_CANCEL_ENABLE|PTHREAD_CANCEL_DEFERRED;
    return t;
}
static void _pthread_deallocate(LabThread *t,bool from_mach) {
    CHECK(!from_mach && t!=initial);
    CHECK(t->freesize==PAGE || (t->freesize==MAPPING && rolled_back==(uintptr_t)t->freeaddr));
    CHECK(!syscall6(73,(long)t->freeaddr,t->freesize,0,0,0,0));
}
#undef errno
#define errno (*(int *)_os_tsd_get_direct(__TSD_ERRNO))
static LabThread *__bsdthread_create(void *(*fn)(void *),void *arg,void *stack,LabThread *t,unsigned flags) {
    CHECK(flags==custom_stack && stack==t && fn==t->fun);
    if(reject_create) {
        rolled_back=(uintptr_t)t->freeaddr;
        errno=EAGAIN;
        return (LabThread *)-1;
    }
    long r=syscall6(create_call,(long)fn,(long)arg,(long)stack,(long)t,flags,0);
    if(r<0) { errno=-r; return (LabThread *)-1; }
    return (LabThread *)r;
}
static void __bsdthread_terminate(void *base,size_t n,mach_port_t port,semaphore_t s) {
    CHECK((n==STACK || n==MAPPING) && !s);
    syscall6(terminate_call,(long)base,n,port,s,0,0);
    stop(__LINE__);
}
static int lab_wait(unsigned op,void *gate,uint64_t port,unsigned timeout) {
    CHECK(op==(UL_UNFAIR_LOCK|ULF_NO_ERRNO) && !timeout);
    publish(&waiting,1);
    long rc=syscall6(wait_call,op,(long)gate,port,timeout,0,0);
    CHECK(!rc || rc==-EINTR || rc==-EFAULT);
    return rc;
}
#define __ulock_wait lab_wait
#define __ulock_wake(op,gate,val) syscall6(wake_call,op,(long)(gate),val,0,0,0)
void pthread_exit(void *) __attribute__((noreturn));
#include "pthread_cancelable.c.inc"
#include "pthread.c.inc"

typedef struct {
    LabThread *thread;
    uintptr_t stack;
    unsigned ready,destructors,handlers,finished;
    int error;
} Job;
static Job jobs[2];
#ifdef APPLE_SYNC
static Job peers[2];
#ifdef APPLE_DISPATCH
static Job executors[2];
#endif
#endif
static pthread_key_t job_key;

// The earlier workers use a separate entry path. This adapter supplies the
// TSD base explicitly because our XNU registration has no pthread offset.
void lab_start(LabThread *t,long port,void *arg) {
    Job *j=arg;
    bool known=j==jobs || j==jobs+1;
#ifdef APPLE_SYNC
    known=known || j==peers || j==peers+1;
#endif
#ifdef APPLE_DISPATCH
    known=known || j==executors || j==executors+1;
#endif
    CHECK(known && t->arg==j && MACH_PORT_VALID(port));
    t->tsd[__TSD_MACH_THREAD_SELF]=(void *)(uintptr_t)port;
    t->tsd[__TSD_ERRNO]=&j->error;
    trap8(0x80000000,(long)t->tsd,0,0,2,0,0,0,0);
    CHECK(_os_tsd_get_base()==t->tsd);
    _pthread_start(t,port,t->fun,arg,STACK,PTHREAD_START_CUSTOM|PTHREAD_START_TSD_BASE_SET);
    stop(__LINE__);
}

static void cleanup(void *arg) {
    unsigned n=(uintptr_t)arg;
    Job *j=pthread_getspecific(job_key);
    CHECK(j==jobs+1 && n==2-j->handlers && !j->destructors);
    j->handlers++;
}
static void destroy(void *ptr) {
    Job *j=ptr;
    CHECK(j==pthread_self()->arg && !pthread_getspecific(job_key));
    CHECK(j->handlers==(j==jobs ? 0 : 2));
    if(++j->destructors==1) CHECK(!pthread_setspecific(job_key,j));
    else {
        CHECK(j->destructors==2);
        publish(&j->finished,1);
    }
}

#ifdef LAB_PRIORITY
int lab_on_initial_thread(void) { return pthread_self()==initial; }
extern int lab_priority_worker(void);
#endif
static void *task(void *arg) {
#ifdef LAB_PRIORITY
    if(arg==jobs) CHECK(lab_priority_worker());
#endif
    Job *j=arg;
    LabThread *t=pthread_self();
    CHECK(t->arg==arg && !pthread_getspecific(job_key) && !pthread_setspecific(job_key,j));
    j->stack=(uintptr_t)t->freeaddr;
    CHECK((uintptr_t)&t>=j->stack && (uintptr_t)&t<j->stack+STACK);
    unsigned char *result=mfm_alloc(193);
    CHECK(result && mfm_claimed_address(result));
    for(unsigned i=0;i<193;i++) result[i]=(j==jobs ? 19 : 87)+i;
    publish(&j->ready,1);
    CHECK(await_phase(&waiting,1));
    if(j==jobs) {
        CHECK(await_phase(&jobs[1].finished,1));
        return result;
    }
    // The main thread already owns the join on the first worker.
    CHECK(pthread_join(jobs[0].thread,NULL)==EINVAL);
    // Assign the code pointers at runtime. The interpreter cannot rebase data.
    struct __darwin_pthread_handler_rec first,second;
    first.__routine=second.__routine=cleanup;
    first.__arg=(void *)1;
    first.__next=NULL;
    second.__arg=(void *)2;
    second.__next=&first;
    t->__cleanup_stack=&second;
    pthread_exit(result);
}

// No new mappings are allocated between the workers' exits and these checks.
static void released(uintptr_t base,unsigned pages) {
    for(unsigned p=0;p<pages;p++) {
        for(unsigned i=0;;i++) {
            long r=syscall6(74,base+PAGE*p,PAGE,3,0,0,0);
            if(r==-ENOMEM) break;
            CHECK(!r && i<500);
            syscall6(wait_call,compare_wait,(long)&waiting,1,1000,0,0);
        }
    }
}
static void solitary(void) {
    lab_lock(&_pthread_list_lock);
    CHECK(_pthread_count==1 && TAILQ_FIRST(&__pthread_head)==initial &&
          !TAILQ_NEXT(initial,tl_plist) && !initial->tl_join_ctx);
    lab_unlock(&_pthread_list_lock);
}
void run_threads(void) {
    initial=pthread_self();
    initial->tl_joinable=true;
    _pthread_count=1;
    solitary();
    CHECK(pthread_join(initial,NULL)==EDEADLK);
    CHECK(!pthread_key_create(&job_key,destroy));

    // Make the syscall adapter fail once after insertion in the thread list.
    int saved=errno;
    LabThread *unused=initial;
    reject_create=1;
    CHECK(pthread_create(&unused,NULL,task,jobs)==EAGAIN && !unused && rolled_back);
    reject_create=0;
    errno=saved;
    solitary();
    released(rolled_back,5);

    for(Job *j=jobs;j<jobs+2;j++) {
        CHECK(!pthread_create(&j->thread,NULL,task,j));
        CHECK(await_phase(&j->ready,1) && j->stack+STACK==(uintptr_t)j->thread);
    }
    CHECK(jobs[0].thread!=jobs[1].thread && __is_threaded);
    for(Job *j=jobs;j<jobs+2;j++) {
        if(j==jobs+1) {
            // The exit-first case must leave just its thread record mapped.
            released(j->stack,4);
            lab_lock(&_pthread_list_lock);
            CHECK(j->thread->tl_exit_gate==MACH_PORT_DEAD && j->thread->tl_joiner_cleans_up);
            lab_unlock(&_pthread_list_lock);
        }
        void *out=NULL;
        CHECK(!pthread_join(j->thread,&out) && j->destructors==2);
        released(j->stack,5);
        CHECK(pthread_join(j->thread,NULL)==ESRCH);
        CHECK(mfm_alloc_size(out)==208);
        unsigned char *bytes=out;
        for(unsigned i=0;i<193;i++) CHECK(bytes[i]==(unsigned char)((j==jobs ? 19 : 87)+i));
        mfm_free(out);
    }
    solitary();
    CHECK(!pthread_getspecific(job_key) && !pthread_key_delete(job_key));
}

#ifdef APPLE_SYNC
#include "sync.h"
#endif

#ifdef APPLE_DISPATCH
#include "dispatch_lab.h"
#ifdef LAB_IO
#include "launch_queue.h"
#ifdef LAB_LANGUAGE
#include "language_queue.h"
#endif
#endif
#endif
