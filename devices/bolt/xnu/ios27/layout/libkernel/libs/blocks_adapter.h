// Plain blocks only. Synchronous once callouts borrow the block. Asynchronous
// submissions use Apple's copy, invoke and release path.
#include <Block.h>
typedef void (^dispatch_block_t)(void);
#define DC_FLAG_BLOCK 16
#define _dispatch_Block_copy(work) ((void *)_Block_copy(work))
#define _dispatch_block_has_private_data(work) 0
#define _dispatch_continuation_init_slow(...) (stop(__LINE__),0)
static void invoke_borrowed(void *ctx) {
    dispatch_block_t block=ctx;
    block();
}
#define _dispatch_Block_invoke(work) invoke_borrowed
#include "init.c.inc"

typedef uintptr_t dispatch_once_t;
typedef uint32_t dispatch_lock;
struct lab_gate_s { dispatch_lock dgl_lock; };
typedef struct lab_gate_s *dispatch_gate_t;
typedef union { uintptr_t dgo_once; struct lab_gate_s dgo_gate; } *dispatch_once_gate_t;
#define DLOCK_ONCE_UNLOCKED 0
#define DLOCK_ONCE_DONE UINTPTR_MAX
#define DLOCK_WAITERS_BIT 1u
#define HAVE_UL_UNFAIR_LOCK 1
#define _dispatch_lock_value_for_self() (_pthread_mutex_ulock_self_owner_value() & ~3u)
#define _dispatch_lock_is_locked_by(v,self) (((v)&~3u)==(self))
#define _dispatch_lock_is_locked_by_self(v) _dispatch_lock_is_locked_by(v,_dispatch_lock_value_for_self())
static unsigned once_waiter;
static void lab_once_wait(dispatch_lock *p,dispatch_lock expected) {
    publish(&once_waiter,1);
    CHECK(!wait_word(p,expected));
}
#define _dispatch_unfair_lock_wait(p,v,t,f) lab_once_wait(p,v)
#define _dispatch_unfair_lock_wake(p,f) wake_word(p)
void dispatch_once_f(dispatch_once_t *,void *,dispatch_function_t);
#include "lock.h.inc"
#include "lock.c.inc"
#include "once.c.inc"
