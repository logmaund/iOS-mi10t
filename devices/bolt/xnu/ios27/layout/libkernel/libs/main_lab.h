#include "main_objects.h"
void submit_events(dispatch_queue_t,dispatch_queue_t,Counter *,Counter *,int);

// Separate from lanes[] so that the worker scheduler can never drain it.
static struct dispatch_queue_s main_lane;
static unsigned pump_waiting,event_index,pump_done;
void wait_for_pump(unsigned pass) {
    CHECK(pthread_self()!=initial && await_phase(&pump_waiting,pass));
}
void record_event(unsigned index,int result) {
    CHECK(index==event_index++ && index<=4);
    CHECK((pthread_self()==initial)==(index!=0));
    switch(index) {
        case 0: CHECK(result==61 && !destroyed); break;
        case 1: CHECK(result==43 && destroyed==1); break;
        case 2: CHECK(result==21 && destroyed==2); break;
        case 3: CHECK(!result && destroyed==2); break;
        case 4: CHECK(result==20 && destroyed==2); break;
    }
}
void finish_pump(void) {
    CHECK(pthread_self()==initial && main_running && !pump_done);
    pump_done=1;
}
// Called with the scheduler lock held. Client work may submit new items.
static void run_main_block(dispatch_queue_t q) {
    CHECK(pthread_self()==initial && !main_running);
    CHECK(!os_mpsc_looks_empty(os_mpsc(q,items)) && !q->active);
    dispatch_continuation_t dc=os_mpsc_get_head(os_mpsc(q,items));
    os_mpsc_pop_head(os_mpsc(q,items),dc,do_next);
    CHECK(dc->dc_flags==(DC_FLAG_CONSUME|DC_FLAG_ALLOCATED|DC_FLAG_BLOCK));
    q->active=1;
    unlock();
    main_running=1;
    _dispatch_client_callout(dc->dc_ctxt,dc->dc_func);
    main_running=0;
    mfm_free(dc);
    lock();
    q->active=0;
}
static void pump_events(dispatch_queue_t q,Counter *peer) {
    CHECK(pthread_self()==initial && !main_running);
    lock();
    CHECK(os_mpsc_looks_empty(os_mpsc(q,items)));
    publish(&pump_waiting,1);
    // The worker posts both callbacks and drops its captures before the
    // main thread releases the peer. Dispatch must never invoke inline.
    while(retired<37 || os_mpsc_looks_empty(os_mpsc(q,items))) wait_for(&changed);
    CHECK(retired==37 && event_index==1 && disposed==5 && peer->refs==1);
    unlock();
    objc_release(peer);
    lock();
    while(!pump_done) {
        if(os_mpsc_looks_empty(os_mpsc(q,items))) {
            // The worker cannot post the final event until we reach an
            // empty queue. Hold the queue lock across the transition to wait.
            CHECK(event_index==4 && pump_waiting==1);
            publish(&pump_waiting,2);
            while(os_mpsc_looks_empty(os_mpsc(q,items))) wait_for(&changed);
        }
        run_main_block(q);
    }
    while(retired<38) wait_for(&changed);
    CHECK(retired==38 && pump_waiting==2);
    CHECK(!q->items_head && !q->items_tail && q->base.refs==1);
    unlock();
}
static void run_main_queue(void) {
    register_counters();
    main_lane.width=1;
    main_lane.base=(struct dispatch_object_s){D_QUEUE,1};
    Counter *target=new_counter(&derived_counter),*peer=new_counter(&base_counter);
    submit_events(serial_q,&main_lane,target,peer,20);
    CHECK(target->refs==2 && peer->refs==1);
    objc_release(target);
    pump_events(&main_lane,peer);
    CHECK(event_index==5 && disposed==10 && destroyed==2);
    CHECK(direct_hits==2 && inherited_hits==1 && nil_hits==2);
    CHECK(copied>=3 && live_loads==1 && empty_loads==2 && zeroed==2);
    for(unsigned i=0;i<16;i++) CHECK(!weak_slots[i]);
}
