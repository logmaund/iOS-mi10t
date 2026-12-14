// Included in lifecycle.c to reuse the guest queue, worker and pthread list.
extern void lab_launch_invoke(void *);
extern void lab_setup_entry(void *);
dispatch_once_t lab_sentinel_once;
unsigned lab_submitted;
char lab_launch_block,lab_once_block;
static unsigned submissions,launch_calls,slow_calls,prepared,queue_claims,queue_drops,launch_retired;
static Job *launch_job;
static dispatch_queue_t launch_queue(long qos,unsigned long flags) {
    // Only the default QoS used in this startup sequence is provisioned.
    return qos==25 && !flags ? parallel_q : NULL;
}
dispatch_queue_t lab_global_queue(long qos,unsigned long flags) {
    CHECK(pthread_self()==initial && !lab_submitted && !queue_claims && !queue_drops);
    CHECK(!launch_queue(25,1) && !launch_queue(0,0));
    dispatch_queue_t queue=launch_queue(qos,flags);
    CHECK(queue && queue->width==2 && queue->base.refs==1);
    return queue;
}
dispatch_queue_t lab_queue_claim(dispatch_queue_t queue) {
    CHECK(queue==parallel_q && !queue_claims++);
    return queue; // Runtime-owned global queue.
}
void lab_queue_drop(dispatch_queue_t queue) {
    CHECK(queue==parallel_q && queue_claims==1 && lab_submitted==1 && !queue_drops++);
}
void lab_setup_boundary(void) {
    CHECK(pthread_self()!=initial && !prepared++);
}
void lab_launch_once(dispatch_once_t *token,void *block) {
    CHECK(pthread_self()!=initial && token==&lab_sentinel_once && block==&lab_once_block);
    slow_calls++;
    dispatch_once(token,^{ lab_setup_entry(block); });
}
void lab_submit_launch(dispatch_queue_t queue,void *block) {
    CHECK(queue==parallel_q && block==&lab_launch_block && queue_claims==1 && !lab_submitted);
    CHECK(pthread_self()==initial && !queue->active && !queue->items_head && shutdown_pool);
    lab_submitted=1;
    submissions++;
    launch_retired=retired;
    dispatch_async(queue,^{
        CHECK(pthread_self()!=initial);
        lab_launch_invoke(block);
        launch_calls++;
    });
    // The earlier pool has drained. Its executor consumes the queued item
    // on a fresh pthread and exits on the existing shutdown flag when empty.
    launch_job=&executors[0];
    *launch_job=(Job){0};
    CHECK(!pthread_create(&launch_job->thread,NULL,execute_items,launch_job));
}
int lab_drain_launch(unsigned pass) {
    CHECK(pthread_self()==initial && pass<4);
    if(pass>=2) {
        void *result=NULL;
        CHECK(launch_job && lab_submitted && queue_claims==1 && queue_drops==1);
        // lab_start installs the Mach port in the child. Joining before
        // publication would mistake a null port for an already exited job.
        CHECK(await_phase(&launch_job->ready,1));
        int rc=pthread_join(launch_job->thread,&result);
        if(rc) { say("LIBKERNEL launch join error "); say_number(rc); say("\n"); }
        CHECK(!rc);
        CHECK(result==launch_job);
        CHECK(launch_job->ready && launch_retired+1==retired);
        released(launch_job->stack,5);
        solitary();
        CHECK(submissions==pass-1 && launch_calls==pass-1 && prepared==1 && slow_calls==1 && lab_sentinel_once==UINTPTR_MAX);
        CHECK(!parallel_q->active && !parallel_q->items_head && !parallel_q->items_tail &&
              parallel_q->base.refs==1);
        launch_job=NULL;
        lab_submitted=queue_claims=queue_drops=0;
    } else {
        CHECK(!lab_submitted && !launch_job && !queue_claims && !queue_drops &&
              !launch_calls && !slow_calls && !prepared && !lab_sentinel_once);
    }
    return 1;
}
void lab_launch_report(void) {
    say("LIBKERNEL SB IO queue 25, "); say_number(submissions);
    say(" submissions, "); say_number(launch_calls); say(" worker calls, ");
    say_number(prepared); say(" setup boundary\n");
}
