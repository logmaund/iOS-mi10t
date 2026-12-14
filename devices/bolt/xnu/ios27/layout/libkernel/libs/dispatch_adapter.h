// Private environment for libdispatch-1415.100.11. Plain callbacks,
// default priority, and NOW/FOREVER waits are exposed in this experiment.
typedef uint64_t dispatch_time_t;
typedef unsigned pthread_priority_t,dispatch_qos_t,dispatch_block_flags_t;
typedef void (*dispatch_function_t)(void *);
typedef struct dispatch_queue_s *dispatch_queue_t;
typedef union { dispatch_queue_t _dq; } dispatch_queue_class_t __attribute__((transparent_union));
typedef struct dispatch_continuation_s {
    struct dispatch_continuation_s *do_next;
    uintptr_t dc_flags;
    dispatch_function_t dc_func;
    void *dc_ctxt,*dc_data;
    unsigned dc_priority;
#ifdef LAB_SCHEDULING
    uint64_t ticket;
    unsigned *completion;
#endif
} *dispatch_continuation_t;
struct dispatch_object_s { unsigned kind,refs; };
struct dispatch_queue_s {
    struct dispatch_object_s base;
    dispatch_continuation_t items_head,items_tail;
    unsigned width,active,barrier;
#ifdef LAB_QUEUES
    unsigned suspended;
    void *context;
    char label[48];
#ifdef LAB_SCHEDULING
    dispatch_queue_t target;
    unsigned rank;
    bool managed,immutable;
#endif
#endif
};
typedef struct dispatch_group_s {
    struct dispatch_object_s base;
    void *do_next;
    dispatch_queue_t do_targetq;
    unsigned do_ref_cnt;
    union { uint64_t dg_state; struct { uint32_t dg_bits,dg_gen; }; };
    dispatch_continuation_t dg_notify_head,dg_notify_tail;
} *dispatch_group_t;
typedef struct dispatch_semaphore_s {
    struct dispatch_object_s base;
    void *do_next;
    dispatch_queue_t do_targetq;
    long dsema_value,dsema_orig;
    unsigned dsema_sema;
} *dispatch_semaphore_t;

enum { DISPATCH_GROUP_TYPE=1, D_SEMAPHORE=2, D_QUEUE=3,
       DC_FLAG_ALLOCATED=1, DC_FLAG_CONSUME=2, DC_FLAG_GROUP_ASYNC=4,
       DC_FLAG_BARRIER=8, DISPATCH_BLOCK_HAS_PRIORITY=1 };
#define DISPATCH_TIME_NOW 0ull
#define DISPATCH_TIME_FOREVER UINT64_MAX
#define DISPATCH_ALWAYS_INLINE __attribute__((always_inline))
#define DISPATCH_NOINLINE __attribute__((noinline))
#define DISPATCH_FALLTHROUGH __attribute__((fallthrough))
#define DISPATCH_BAD_INPUT NULL
#define DISPATCH_OBJECT_LISTLESS NULL
#define DISPATCH_CLIENT_CRASH(v,s) stop(__LINE__)
#define DISPATCH_INTERNAL_CRASH(v,s) stop(__LINE__)
#define likely(x) __builtin_expect(!!(x),1)
#define unlikely(x) __builtin_expect(!!(x),0)
#define __ATOMIC_dependency __ATOMIC_ACQUIRE
#define _os_atomic_basetypeof(p) __typeof__(*(p))
#define os_atomic_store(p,v,o) __atomic_store_n((p),(v),__ATOMIC_##o)
#define os_atomic_store2o(p,f,v,o) os_atomic_store(&(p)->f,v,o)
#define os_atomic_load2o(p,f,o) os_atomic_load(&(p)->f,o)
#define os_atomic_inc2o(p,f,o) __atomic_add_fetch(&(p)->f,1,__ATOMIC_##o)
#define os_atomic_dec2o(p,f,o) __atomic_sub_fetch(&(p)->f,1,__ATOMIC_##o)
#define os_atomic_add_orig2o(p,f,v,o) __atomic_fetch_add(&(p)->f,v,__ATOMIC_##o)
#define os_atomic_sub_orig2o(p,f,v,o) __atomic_fetch_sub(&(p)->f,v,__ATOMIC_##o)
#define os_atomic_cmpxchg(p,old,v,o) ({ __typeof__(*(p)) expected_=(old); \
    __atomic_compare_exchange_n(p,&expected_,v,0,__ATOMIC_##o,__ATOMIC_RELAXED); })
#define os_atomic_cmpxchgv2o(p,f,old,v,out,o) ({ __typeof__((p)->f) seen_=(old); \
    bool ok_=__atomic_compare_exchange_n(&(p)->f,&seen_,v,0,__ATOMIC_##o,__ATOMIC_RELAXED); \
    *(out)=seen_; ok_; })
#define os_atomic_rmw_loop2o(p,f,old,next,o,...) os_atomic_rmw_loop(&(p)->f,old,next,o,__VA_ARGS__)
#define os_atomic_rmw_loop_give_up_with_fence(o,action) { __atomic_thread_fence(__ATOMIC_##o); action; }
#define _dispatch_set_enqueuer_for(p) ((void)0)
#define _dispatch_clear_enqueuer() ((void)0)
// Queue access is locked. Notification registration has a single producer
// and no simultaneous final leave, so an unfinished link is a test error.
#define _dispatch_wait_for_enqueuer(...) (stop(__LINE__),NULL)
#define DISPATCH_VTABLE(x) D_KIND_##x
#define D_KIND_group DISPATCH_GROUP_TYPE
#define D_KIND_semaphore D_SEMAPHORE
#define dx_type(obj) ((obj)->kind)
#define _dispatch_get_default_queue(x) NULL
#define _dispatch_retain(p) __atomic_add_fetch(&(p)->base.refs,1,__ATOMIC_RELAXED)
#define _dispatch_release_n(p,n) CHECK(__atomic_fetch_sub(&(p)->base.refs,n,__ATOMIC_RELEASE)>(n))
#define _dispatch_release(p) _dispatch_release_n(p,1)
static void *_dispatch_object_alloc(unsigned kind,size_t n) {
    struct dispatch_object_s *o=mfm_alloc(n);
    CHECK(o && !o->refs);
    o->kind=kind;
    o->refs=1;
    return o;
}
static dispatch_continuation_t _dispatch_continuation_alloc(void) {
    dispatch_continuation_t dc=mfm_alloc(sizeof(*dc));
    CHECK(dc && !dc->do_next && !dc->dc_flags);
    return dc;
}
#define _dispatch_continuation_alloc_cacheonly() NULL
#define _dispatch_continuation_alloc_from_heap _dispatch_continuation_alloc
#define _dispatch_priority_propagate() 0
#define _dispatch_continuation_voucher_set(dc,flags) CHECK(!(flags))
#define _dispatch_continuation_priority_set(dc,q,pp,flags) ((dc)->dc_priority=(pp))
#define _dispatch_qos_from_pp(pp) (pp)
#define _dispatch_client_callout(ctx,fn) (fn)(ctx)
#define _dispatch_trace_item_complete(dc) ((void)0)
void dispatch_group_leave(dispatch_group_t);
static void dx_push(dispatch_queue_t,dispatch_continuation_t,dispatch_qos_t);

// The kernel wait is bounded to turn a missed wake into a failed boot.
static unsigned group_wait_started;
static int wait_word(unsigned *p,unsigned expected) {
    long rc=syscall6(wait_call,UL_COMPARE_AND_WAIT|ULF_NO_ERRNO,(long)p,expected,5000000,0,0);
    CHECK(rc>=0 || rc==-EINTR || rc==-ETIMEDOUT);
    return rc==-ETIMEDOUT ? ETIMEDOUT : 0;
}
static void wake_word(unsigned *p) {
    long rc=syscall6(wake_call,UL_COMPARE_AND_WAIT|ULF_NO_ERRNO|ULF_WAKE_ALL,(long)p,0,0,0,0);
    CHECK(!rc || rc==-ENOENT);
}
static int _dispatch_wait_on_address(unsigned *p,unsigned expected,uint64_t timeout,unsigned flags) {
    CHECK(timeout==DISPATCH_TIME_FOREVER && !flags);
    publish(&group_wait_started,1);
    return wait_word(p,expected);
}
#define _dispatch_wake_by_address wake_word
#define _DSEMA4_TIMEOUT() ETIMEDOUT
#define _dispatch_sema4_init(p,policy) (*(p)=0)
#define _dispatch_sema4_create(p,policy) ((void)0)
#define _dispatch_sema4_timedwait(p,t) (stop(__LINE__),1)
static void _dispatch_sema4_signal(unsigned *p,unsigned n) {
    __atomic_fetch_add(p,n,__ATOMIC_RELEASE);
    wake_word(p);
}
static void _dispatch_sema4_wait(unsigned *p) {
    for(;;) {
        unsigned count=__atomic_load_n(p,__ATOMIC_RELAXED);
        if(!count) CHECK(!wait_word(p,0));
        else if(os_atomic_cmpxchg(p,count,count-1,acquire)) return;
    }
}

#ifdef APPLE_BLOCKS
#include "blocks_adapter.h"
#endif
#include "semaphore_internal.h.inc"
#include "inline_internal.h.inc"
#include "queue.c.inc"
#include "semaphore.c.inc"
