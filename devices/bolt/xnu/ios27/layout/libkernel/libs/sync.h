#include <sys/_types/_timespec.h>
// Included after the lifecycle fixture so the workers use the same Apple
// create, exit and join path. Only process-private, noncancelable ulocks.
typedef struct { struct { uint32_t uval; } ulock; } LabMutex;
typedef struct { _Alignas(8) uint32_t c_seq[2]; unsigned misalign; } LabCond;
#define pthread_mutex_t LabMutex
#define pthread_cond_t LabCond
#define PTHREAD_NOEXPORT_VARIANT
#define _PTHREAD_MUTEX_ULOCK_OWNER_MASK 0xfffffffcu
#define _PTHREAD_MUTEX_ULOCK_WAITERS_BIT 1u
#define _PTHREAD_MUTEX_ULOCK_UNLOCKED_VALUE 0u
#define __pthread_mutex_ulock_adaptive_spin 0
#define PTHREAD_TRACE(...) ((void)0)
#define PLOCKSTAT_MUTEX_BLOCK(...) ((void)0)
#define PLOCKSTAT_MUTEX_BLOCKED(...) ((void)0)
#define PLOCKSTAT_MUTEX_ERROR(...) ((void)0)
#define PLOCKSTAT_MUTEX_ACQUIRE(...) ((void)0)
#define PLOCKSTAT_MUTEX_RELEASE(...) ((void)0)
#define __ATOMIC_relaxed __ATOMIC_RELAXED
#define __ATOMIC_release __ATOMIC_RELEASE
#define os_atomic_xchg(p,v,order) __atomic_exchange_n(p,v,__ATOMIC_##order)
#define os_atomic_cmpxchgv(p,old,v,seen,order) ({ \
    uint32_t observed_=(old); \
    bool ok_=__atomic_compare_exchange_n(p,&observed_,v,0,__ATOMIC_##order,__ATOMIC_RELAXED); \
    *(seen)=observed_; ok_; })
#define os_atomic_add(p,v,order) __atomic_add_fetch(p,v,__ATOMIC_##order)
#undef os_atomic_rmw_loop
#define os_atomic_rmw_loop(p,old,next,order,...) do { \
    (old)=__atomic_load_n(p,__ATOMIC_RELAXED); \
    do __VA_ARGS__ while(!__atomic_compare_exchange_n(p,&(old),(next),0,__ATOMIC_##order,__ATOMIC_RELAXED)); \
} while(0)
#define os_atomic_rmw_loop_give_up(action) action
static unsigned contended;
static int mutex_wait(unsigned op,void *word,uint32_t state,unsigned timeout) {
    CHECK(op==(UL_UNFAIR_LOCK|ULF_NO_ERRNO) && !timeout);
    publish(&contended,1);
    return syscall6(wait_call,op,(long)word,state,timeout,0,0);
}
#undef __ulock_wait
#define __ulock_wait mutex_wait
#include "pthread_mutex.c.inc"

enum { _PTHREAD_COND_SIG_pristine=1,_PTHREAD_COND_SIG_ulock,_PTHREAD_COND_SIG_psynch };
static int _pthread_cond_check_init(LabCond *c,uint32_t *sig) {
    CHECK(!c->misalign);
    *sig=_PTHREAD_COND_SIG_ulock;
    return 0;
}
#define _pthread_psynch_cond_signal(...) (stop(__LINE__),0)
#define pthread_cleanup_push(...) stop(__LINE__)
#define pthread_cleanup_pop(...) stop(__LINE__)
#define pthread_testcancel() stop(__LINE__)
#define __ulock_wait2(op,p,v,t,v2) syscall6(544,op,(long)(p),v,t,v2,0)
#ifndef NSEC_PER_SEC
#define NSEC_PER_SEC 1000000000ull
#endif
#define os_mul_and_add_overflow(s,n,f,out) \
    (__builtin_mul_overflow(s,n,out) || __builtin_add_overflow(*(out),f,out))
int pthread_cond_broadcast(LabCond *);
#include "pthread_cond.c.inc"

void zones_begin(void);
void *zone_input(unsigned);
void *zone_process(unsigned,void *);
void zone_result(unsigned,void *);

static LabMutex mutex;
static LabCond changed,gate;
static unsigned parked,permit,claimed,open_gate,completed;
static void *inputs[2];
static void owned(void) {
    uint32_t owner=_pthread_mutex_ulock_self_owner_value();
    CHECK(owner && (__atomic_load_n(&mutex.ulock.uval,__ATOMIC_RELAXED)&
          _PTHREAD_MUTEX_ULOCK_OWNER_MASK)==owner);
}
static void lock(void) {
    CHECK(!_pthread_mutex_ulock_lock(&mutex,false));
    owned();
}
static void unlock(void) {
    owned();
    CHECK(!_pthread_mutex_ulock_unlock(&mutex));
}
static void wait_for(LabCond *c) {
    struct timespec timeout={5,0};
    CHECK(!_pthread_ulock_cond_wait(c,&mutex,&timeout,PTHREAD_CONFORM_UNIX03_NOCANCEL));
    owned();
}
static void *peer(void *arg) {
    Job *j=arg;
    j->stack=(uintptr_t)pthread_self()->freeaddr;
    CHECK(_pthread_mutex_ulock_lock(&mutex,true)==EBUSY);
    publish(&j->ready,1);
    lock();
    parked++;
    CHECK(!pthread_cond_signal(&changed));
    while(!open_gate) {
        if(permit) {
            permit--;
            claimed++;
            CHECK(!pthread_cond_signal(&changed));
        }
        wait_for(&gate);
    }
    unsigned i=j-peers;
    void *out=zone_process(i,inputs[i]);
    // Keep both stacks mapped until the last zone resize has finished.
    completed++;
    if(completed==2) CHECK(!pthread_cond_signal(&changed));
    while(completed!=2) wait_for(&changed);
    unlock();
    return out;
}

void run_sync(void) {
    zones_begin();
    void *old=initial->tsd[__TSD_MACH_THREAD_SELF];
    long port=trap8(-27,0,0,0,0,0,0,0,0);
    CHECK(MACH_PORT_VALID(port));
    initial->tsd[__TSD_MACH_THREAD_SELF]=(void *)(uintptr_t)port;
    CHECK(!_pthread_mutex_ulock_lock(&mutex,true));
    owned();
    // An empty signal must not be saved for a later waiter.
    CHECK(!pthread_cond_signal(&gate));
    struct timespec short_wait={0,2000000};
    CHECK(_pthread_ulock_cond_wait(&gate,&mutex,&short_wait,PTHREAD_CONFORM_UNIX03_NOCANCEL)==ETIMEDOUT);
    owned();
    for(unsigned i=0;i<2;i++) {
        Job *j=peers+i;
        inputs[i]=zone_input(i);
        CHECK(!pthread_create(&j->thread,NULL,peer,j));
        CHECK(await_phase(&j->ready,1));
    }
    CHECK(await_phase(&contended,1));
    while(parked!=2) wait_for(&changed);
    pthread_ulock_cond_state_u *state=_pthread_ulock_cond_state(&gate);
    CHECK(state->waiters==2 && !state->signal);
    permit=1;
    CHECK(!pthread_cond_signal(&gate));
    CHECK(state->signal==1);
    while(!claimed) wait_for(&changed);
    CHECK(claimed==1 && !permit && !completed && state->waiters==2);
    open_gate=1;
    CHECK(!pthread_cond_broadcast(&gate));
    CHECK(state->signal==2);
    unlock();
    void *results[2];
    for(unsigned i=0;i<2;i++) CHECK(!pthread_join(peers[i].thread,&results[i]));
    for(unsigned i=0;i<2;i++) {
        released(peers[i].stack,5);
        zone_result(i,results[i]);
    }
    CHECK(completed==2 && !mutex.ulock.uval && !state->waiters && !state->signal);
    state=_pthread_ulock_cond_state(&changed);
    CHECK(!state->waiters && !state->signal);
#ifdef APPLE_DISPATCH
    extern void run_dispatch(void);
    run_dispatch();
#endif
    initial->tsd[__TSD_MACH_THREAD_SELF]=old;
    CHECK(!trap8(-18,mach_task_self(),port,0,0,0,0,0,0));
    solitary();
}
