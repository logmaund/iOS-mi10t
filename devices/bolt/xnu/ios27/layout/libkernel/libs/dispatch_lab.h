#include "dispatch_adapter.h"
static void dx_push(dispatch_queue_t q,dispatch_continuation_t dc,dispatch_qos_t qos) {
    CHECK(q && !qos && dc->dc_func);
    lock();
#ifdef LAB_SCHEDULING
    if(q->managed) {
        static uint64_t next_ticket;
        CHECK(q->base.refs && q->base.refs<UINT32_MAX);
        q->base.refs++;
        dc->ticket=++next_ticket;
    }
#endif
    os_mpsc_push_item(os_mpsc(q,items),dc,do_next);
    CHECK(!pthread_cond_broadcast(&changed));
    unlock();
}

// Two runtime-owned queues share a two-thread pool. Hold the scheduler lock
// for selection and bookkeeping only. Client callouts may submit more work.
#ifdef LAB_SCHEDULING
enum { lane_count=7 };
#elif defined(LAB_QUEUES)
enum { lane_count=4 };
#else
enum { lane_count=2 };
#endif
static struct dispatch_queue_s lanes[lane_count];
#define serial_q (&lanes[0])
#define parallel_q (&lanes[1])
static unsigned shutdown_pool,retired;
#ifdef LAB_SCHEDULING
#include "scheduling.h"
#endif
static dispatch_continuation_t pick(dispatch_queue_t *selected) {
    for(unsigned i=0;i<lane_count;i++) {
#ifdef LAB_SCHEDULING
        if(i==2) return sch_pick(selected);
#endif
        dispatch_queue_t q=&lanes[i];
#ifdef LAB_QUEUES
        if(q->suspended) continue;
#endif
        if(q->active>=q->width || q->barrier || os_mpsc_looks_empty(os_mpsc(q,items))) continue;
        dispatch_continuation_t dc=os_mpsc_get_head(os_mpsc(q,items));
        if(dc->dc_flags&DC_FLAG_BARRIER) {
            if(q->active) continue;
            q->barrier=1;
        }
        os_mpsc_pop_head(os_mpsc(q,items),dc,do_next);
        q->active++;
        *selected=q;
        return dc;
    }
    return NULL;
}

static void *execute_items(void *arg) {
    Job *j=arg;
    j->stack=(uintptr_t)pthread_self()->freeaddr;
    publish(&j->ready,1);
    lock();
    for(;;) {
        dispatch_queue_t q=NULL;
        dispatch_continuation_t dc=pick(&q);
        if(!dc) {
            if(shutdown_pool) break;
            wait_for(&changed);
            continue;
        }
        unlock();
        CHECK((dc->dc_flags&DC_FLAG_CONSUME) && (dc->dc_flags&DC_FLAG_ALLOCATED));
        if(dc->dc_flags&DC_FLAG_GROUP_ASYNC) _dispatch_continuation_with_group_invoke(dc);
        else _dispatch_client_callout(dc->dc_ctxt,dc->dc_func);
#ifdef LAB_SCHEDULING
        unsigned *completion=dc->completion;
#endif
        mfm_free(dc);
        lock();
        CHECK(q->active);
        q->active--;
        q->barrier=0;
#ifdef LAB_SCHEDULING
        if(q->managed) {
            for(dispatch_queue_t p=q->target;p;p=p->target) {
                CHECK(p->active==1);
                p->active--;
            }
            sch_drop(q);
        }
        if(completion) *completion=1;
#endif
        retired++;
        CHECK(!pthread_cond_broadcast(&changed));
    }
    unlock();
    return j;
}

static dispatch_semaphore_t notices,arrivals,permits;
static unsigned serial_next,notifications,pre_done,barrier_seen,after_mask;
static LabThread *started_by[2];

static void serial_item(void *ctx) {
    unsigned seq=(uintptr_t)ctx;
    CHECK(pthread_self()!=initial && seq==serial_next);
    // Force a nonempty group wait, independently of the guest scheduler.
    if(!seq) CHECK(await_phase(&group_wait_started,1));
    serial_next++;
}
static void notified(void *ctx) {
    CHECK(pthread_self()!=initial && serial_next==17);
    CHECK((uintptr_t)ctx==notifications);
    if(notifications==3) CHECK(after_mask==255 && barrier_seen==1);
    notifications++;
    dispatch_semaphore_signal(notices);
}
static void before(void *ctx) {
    unsigned i=(uintptr_t)ctx;
    CHECK(i<2 && pthread_self()!=initial);
    lock();
    CHECK(!barrier_seen && !started_by[i]);
    started_by[i]=pthread_self();
    unlock();
    dispatch_semaphore_signal(arrivals);
    CHECK(!dispatch_semaphore_wait(permits,DISPATCH_TIME_FOREVER));
    lock();
    CHECK(!barrier_seen);
    pre_done++;
    unlock();
}
static void fence_item(void *ctx) {
    lock();
    CHECK(!ctx && pthread_self()!=initial && pre_done==2 && !after_mask && !barrier_seen);
    CHECK(parallel_q->barrier && parallel_q->active==1);
    barrier_seen=1;
    unlock();
}
static void after(void *ctx) {
    unsigned bit=1u<<(uintptr_t)ctx;
    lock();
    CHECK(!parallel_q->barrier && barrier_seen==1 && pre_done==2 && !(after_mask&bit));
    after_mask|=bit;
    unlock();
}
static void consume(dispatch_semaphore_t s) {
    CHECK(!dispatch_semaphore_wait(s,DISPATCH_TIME_FOREVER));
}
static void dispose_semaphore(dispatch_semaphore_t s) {
    CHECK(s->base.refs==1 && !s->dsema_value && !s->dsema_sema);
    CHECK(dispatch_semaphore_wait(s,DISPATCH_TIME_NOW)==ETIMEDOUT && !s->dsema_value);
    mfm_free(s);
}

#ifdef APPLE_BLOCKS
#include "blocks_lab.h"
#ifdef APPLE_MAINQUEUE
#include "main_lab.h"
#ifdef APPLE_RUNLOOP
#include "runloop.h"
#ifdef LAB_RPC
#ifdef LAB_QUEUES
#include "queue_sources.h"
#endif
#include "rpc_lab.h"
#ifdef LAB_SCHEDULING
#include "scheduling_lab.h"
#ifdef LAB_DATA
#include "dispatch_data.h"
#include "data_lab.h"
#ifdef LAB_XPC_DATA
#include "xpc_data.h"
#include "xpc_data_lab.h"
#ifdef LAB_VALUES
#include "xpc_values.h"
#include "xpc_connection.h"
#include "xpc_values_lab.h"
#ifdef LAB_ENDPOINTS
#include "xpc_endpoints_lab.h"
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
void run_dispatch(void) {
    for(unsigned i=0;i<2;i++) {
        lanes[i].width=i+1;
        lanes[i].base=(struct dispatch_object_s){D_QUEUE,1};
    }
    dispatch_group_t group=dispatch_group_create();
    CHECK(!dispatch_semaphore_create(-1));
    notices=dispatch_semaphore_create(0);
    arrivals=dispatch_semaphore_create(0);
    permits=dispatch_semaphore_create(0);
    CHECK(dispatch_semaphore_wait(permits,DISPATCH_TIME_NOW)==ETIMEDOUT);
    CHECK(!dispatch_semaphore_signal(permits) && !dispatch_semaphore_wait(permits,DISPATCH_TIME_NOW));
    CHECK(!dispatch_group_wait(group,DISPATCH_TIME_NOW));
    for(Job *j=executors;j<executors+2;j++) {
        CHECK(!pthread_create(&j->thread,NULL,execute_items,j));
        CHECK(await_phase(&j->ready,1));
    }

    dispatch_async_f(serial_q,NULL,serial_item);
    for(uintptr_t i=1;i<=16;i++) dispatch_group_async_f(group,serial_q,(void *)i,serial_item);
    CHECK(dispatch_group_wait(group,DISPATCH_TIME_NOW)==ETIMEDOUT);
    dispatch_group_notify_f(group,serial_q,NULL,notified);
    dispatch_group_notify_f(group,serial_q,(void *)1,notified);
    CHECK(!dispatch_group_wait(group,DISPATCH_TIME_FOREVER));
    consume(notices);
    consume(notices);
    CHECK(group->dg_gen==1 && notifications==2);
    // Registration against an empty group must enqueue exactly once.
    dispatch_group_notify_f(group,serial_q,(void *)2,notified);
    consume(notices);
    CHECK(notifications==3);

    for(uintptr_t i=0;i<2;i++) dispatch_group_async_f(group,parallel_q,(void *)i,before);
    dispatch_barrier_async_f(parallel_q,NULL,fence_item);
    for(uintptr_t i=0;i<8;i++) dispatch_group_async_f(group,parallel_q,(void *)i,after);
    dispatch_group_notify_f(group,serial_q,(void *)3,notified);
    consume(arrivals);
    consume(arrivals);
    lock();
    CHECK(started_by[0]!=started_by[1] && parallel_q->active==2 && !pre_done && !barrier_seen);
    unlock();
    CHECK(dispatch_group_wait(group,DISPATCH_TIME_NOW)==ETIMEDOUT);
    // Both workers must have decremented the semaphore before either signal.
    for(unsigned tries=0;__atomic_load_n(&permits->dsema_value,__ATOMIC_ACQUIRE)!=-2;tries++) {
        CHECK(tries<500);
        syscall6(wait_call,compare_wait,(long)&group_wait_started,1,1000,0,0);
    }
    CHECK(dispatch_semaphore_signal(permits)==1);
    CHECK(dispatch_semaphore_signal(permits)==1);
    CHECK(!dispatch_group_wait(group,DISPATCH_TIME_FOREVER));
    consume(notices);

    lock();
    while(retired<32) wait_for(&changed);
    CHECK(retired==32 && notifications==4 && after_mask==255);
#ifdef APPLE_BLOCKS
    unlock();
    run_blocks();
#ifdef APPLE_MAINQUEUE
    run_main_queue();
#ifdef APPLE_RUNLOOP
    run_event_loop();
#ifdef LAB_RPC
    run_rpc_loop();
#ifdef LAB_SCHEDULING
    run_scheduling();
#ifdef LAB_DATA
    run_dispatch_data();
#endif
#endif
#endif
#endif
#endif
    lock();
#endif
    for(unsigned i=0;i<2;i++) {
        dispatch_queue_t q=&lanes[i];
        CHECK(!q->active && !q->barrier && !q->items_head && !q->items_tail && q->base.refs==1);
    }
#ifdef LAB_QUEUES
    for(unsigned i=2;i<lane_count;i++) CHECK(!lanes[i].width && !lanes[i].base.refs);
#endif
    shutdown_pool=1;
    CHECK(!pthread_cond_broadcast(&changed));
    unlock();
    for(Job *j=executors;j<executors+2;j++) {
        void *result=NULL;
        CHECK(!pthread_join(j->thread,&result) && result==j);
        released(j->stack,5);
    }
    CHECK(group->dg_gen==2 && !group->dg_bits && group->base.refs==1 &&
          !group->dg_notify_head && !group->dg_notify_tail);
    mfm_free(group);
    dispose_semaphore(permits);
    dispose_semaphore(arrivals);
    dispose_semaphore(notices);
    solitary();
}
