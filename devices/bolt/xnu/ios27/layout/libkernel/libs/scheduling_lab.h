// Hold a common target while filling the sibling queues. The test checks
// order without relying on which worker first wins a scheduling race.
typedef struct {
    dispatch_queue_t root;
    unsigned count,entered,release,active,synced,fires,closed;
} SchTrial;
static void sch_record(SchTrial *t,unsigned expected) {
    CHECK(pthread_self()!=initial && !__atomic_exchange_n(&t->active,1,__ATOMIC_ACQUIRE));
    lock();
    CHECK(t->root->active==1);
    unlock();
    CHECK(t->count==expected);
    if(!expected) {
        publish(&t->entered,1);
        CHECK(await_phase(&t->release,1));
    }
    t->count++;
    __atomic_store_n(&t->active,0,__ATOMIC_RELEASE);
}
static void sch_sync_call(void *ctx) {
    SchTrial *t=ctx;
    CHECK(t->synced==1 && pthread_self()!=initial);
    t->synced=2;
}
static void sch_timer_test(SchTrial *t,dispatch_queue_t q) {
    const uint64_t ms=1000000;
    uint64_t ticks=sch_ticks(ms);
    CHECK(ticks && dispatch_time(1,-1)==1 && dispatch_time(2,INT64_MIN)==1);
    CHECK(dispatch_time(DISPATCH_TIME_FOREVER,1)==DISPATCH_TIME_FOREVER);
    CHECK(dispatch_time(SCH_LIMIT-1,ms)==DISPATCH_TIME_FOREVER);
    CHECK(sch_next(100,135,10)==140 && sch_next(100,140,10)==150);
    CHECK(sch_next(SCH_LIMIT-2,SCH_LIMIT-2,3)==DISPATCH_TIME_FOREVER);

    MQSource source=dispatch_source_create(&_dispatch_source_type_timer,0,0,t->root);
    CHECK(source);
    dispatch_set_target_queue(source,q);
    CHECK(source->queue==q);
    dispatch_source_set_event_handler(source,^{
        CHECK(pthread_self()!=initial && !t->closed);
        t->fires++;
    });
    dispatch_source_set_mandatory_cancel_handler(source,^{
        CHECK(!t->closed && t->fires==4);
        t->closed++;
    });

    // Replace an expired, already queued callback while its queue is held.
    dispatch_suspend(q);
    dispatch_source_set_timer(source,dispatch_time(DISPATCH_TIME_NOW,ms),DISPATCH_TIME_FOREVER,0);
    dispatch_activate(source);
    mq_poll(source);
    dispatch_source_set_timer(source,DISPATCH_TIME_FOREVER,DISPATCH_TIME_FOREVER,0);
    dispatch_resume(q);
    mq_drain(q);
    CHECK(!t->fires && !source->registered);
    loop_empty(&source->loop);

    uint64_t start=dispatch_time(DISPATCH_TIME_NOW,3*ms);
    dispatch_source_set_timer(source,start,4*ms,ms);
    for(unsigned i=0;i<3;i++) {
        uint64_t before=source->deadline;
        mq_poll(source);
        mq_drain(q);
        CHECK(t->fires==i+1 && sch_now()>=before && source->deadline>before);
        CHECK((source->deadline-start)%source->period==0);
    }
    // Replace the next periodic deadline with a single delayed delivery.
    start=dispatch_time(DISPATCH_TIME_NOW,2*ms);
    dispatch_source_set_timer(source,start,DISPATCH_TIME_FOREVER,0);
    mq_poll(source);
    mq_drain(q);
    CHECK(t->fires==4 && sch_now()>=start && !source->registered);
    loop_empty(&source->loop);
    dispatch_source_cancel(source);
    mq_drain(q);
    CHECK(t->closed==1);
    dispatch_release(source);
}
void run_scheduling(void) {
    SchTrial trial={0};
    SchTrial *t=&trial;
    const SchAttr *low=dispatch_queue_attr_make_with_qos_class(NULL,sch_utility,0);
    const SchAttr *high=dispatch_queue_attr_make_with_qos_class(NULL,sch_initiated,0);
    const SchAttr *less=dispatch_queue_attr_make_with_qos_class(high,sch_initiated,-2);
    CHECK(low && high && less && !dispatch_queue_attr_make_with_qos_class(NULL,99,0));
    CHECK(!dispatch_queue_attr_make_with_qos_class(NULL,sch_default,1));
    CHECK(!dispatch_queue_attr_make_with_qos_class(NULL,sch_default,-16));
    dispatch_queue_t root=dispatch_queue_create("root",NULL);
    t->root=root;
    CHECK(root);
    dispatch_suspend(root);
    dispatch_queue_t slow=dispatch_queue_create("utility",low);
    dispatch_queue_t mid=dispatch_queue_create_with_target("relative",less,root);
    dispatch_queue_t fast=dispatch_queue_create_with_target("high",high,root);
    dispatch_queue_t leaf=dispatch_queue_create_with_target("inherit",NULL,fast);
    CHECK(slow && mid && fast && leaf);
    dispatch_set_target_queue(slow,root);
    lock();
    CHECK(!sch_valid_target(root,leaf) && !sch_valid_target(mid,slow));
    CHECK(!sch_valid_target(slow,slow) && root->base.refs==4);
    unlock();
    dispatch_async(slow,^{ sch_record(t,4); });
    dispatch_async(mid,^{ sch_record(t,3); });
    dispatch_async(leaf,^{ sch_record(t,0); });
    dispatch_async(fast,^{ sch_record(t,1); });
    dispatch_async(leaf,^{ sch_record(t,2); });
    CHECK(!t->count);
    dispatch_resume(root);
    CHECK(await_phase(&t->entered,1));
    lock();
    CHECK(root->active==1 && fast->active==1 && leaf->active==1 && !mid->active && !slow->active);
    unlock();
    publish(&t->release,1);
    mq_drain(leaf);
    mq_drain(fast);
    mq_drain(mid);
    mq_drain(slow);
    CHECK(t->count==5 && !t->active);

    dispatch_async(slow,^{ CHECK(!t->synced); t->synced=1; });
    dispatch_sync_f(slow,t,sch_sync_call);
    CHECK(t->synced==2);
    dispatch_sync(leaf,^{
        CHECK(t->synced==2 && pthread_self()!=initial);
        t->synced=3;
    });
    CHECK(t->synced==3);
    sch_timer_test(t,slow);
    dispatch_release(mid);
    dispatch_release(slow);
    dispatch_release(fast);
    dispatch_release(root);
    // The remaining child owns both ancestors and this submission owns
    // the child until its worker retires the item.
    dispatch_suspend(t->root);
    dispatch_async(leaf,^{ sch_record(t,5); });
    dispatch_release(leaf);
    dispatch_resume(t->root);
    lock();
    while(t->root->width) wait_for(&changed);
    CHECK(t->count==6 && !leaf->width && !fast->width && !t->root->base.refs);
    unlock();
}
