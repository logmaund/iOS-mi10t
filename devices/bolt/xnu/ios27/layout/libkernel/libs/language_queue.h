// Use the existing main lane. The notification callback must enqueue a block,
// and the harness drains it only after the posting call has returned.
extern char lab_change_block;
extern void lab_language_invoke(void *);
dispatch_queue_t lab_lang_main;
void lab_lang_queue_init(void) {
    CHECK(pthread_self()==initial && !main_lane.active && !main_lane.items_head);
    lab_lang_main=&main_lane;
}
int lab_lang_running(void) { return main_running && pthread_self()==initial; }
int lab_lang_pending(void) { return main_lane.items_head!=NULL; }
void lab_lang_enqueue(dispatch_queue_t queue,void *block) {
    CHECK(queue==&main_lane && block==&lab_change_block && pthread_self()==initial);
    CHECK(!main_running && !lab_lang_pending());
    dispatch_async(queue,^{ lab_language_invoke(block); });
}
#ifdef LAB_MIGRATION
// Serialize the image task on the test main lane after its caller returns.
// The callback context is owned by the image adapter, never the caller's stack.
extern void lab_image_task(void);
void lab_schedule_image(void *queue) {
    CHECK(queue==&main_lane && pthread_self()==initial && !main_running && !lab_lang_pending());
    dispatch_async(&main_lane,^{ CHECK(queue==&main_lane); lab_image_task(); });
}
#endif
#ifdef LAB_WALLPAPER
extern void lab_wall_task(unsigned);
void lab_schedule_wall(unsigned step) {
    CHECK(step<3 && pthread_self()==initial && !main_running && !lab_lang_pending());
    dispatch_async(&main_lane,^{ lab_wall_task(step); });
}
#endif
#ifdef LAB_CHRONO
extern void lab_ch_run(unsigned);
void lab_schedule_chrono(unsigned task) {
    CHECK(task<3 && pthread_self()==initial && !main_running && !lab_lang_pending());
    dispatch_async(&main_lane,^{ lab_ch_run(task); });
}
#endif
void lab_lang_pump(void) {
    lock();
    CHECK(main_lane.items_head && main_lane.items_head==main_lane.items_tail);
    run_main_block(&main_lane);
    CHECK(!main_lane.items_head && !main_lane.items_tail && main_lane.base.refs==1);
    unlock();
}

#ifdef LAB_BUTTONS
// The launcher pool is already drained. Give each queued comparison one
// executor, then let the original guest thread drain any main-queue update.
extern void lab_hb_run_worker(void),lab_hb_run_main(void);
void *lab_hb_queue(long qos,unsigned long flags) { return launch_queue(qos,flags); }
void lab_hb_schedule(void *queue) {
    if(queue==parallel_q) {
        CHECK(pthread_self()==initial && !main_running && !lab_lang_pending());
        CHECK(shutdown_pool && !parallel_q->active && !parallel_q->items_head && !launch_job);
        dispatch_async(parallel_q,^{
            CHECK(queue==parallel_q && pthread_self()!=initial);
            lab_hb_run_worker();
        });
    } else {
        CHECK(queue==&main_lane && pthread_self()!=initial && !lab_lang_pending());
        dispatch_async(&main_lane,^{
            CHECK(queue==&main_lane && lab_lang_running());
            lab_hb_run_main();
        });
    }
}
void lab_hb_drain(void) {
    Job *job=&executors[0];
    void *result=NULL;
    CHECK(pthread_self()==initial && shutdown_pool && !launch_job);
    CHECK(parallel_q->items_head && parallel_q->items_head==parallel_q->items_tail);
    *job=(Job){0};
    CHECK(!pthread_create(&job->thread,NULL,execute_items,job));
    CHECK(await_phase(&job->ready,1));
    CHECK(!pthread_join(job->thread,&result) && result==job);
    released(job->stack,5);
    solitary();
    CHECK(!parallel_q->active && !parallel_q->items_head && !parallel_q->items_tail && parallel_q->base.refs==1);
}
#endif

#ifdef LAB_ALERTS
extern void lab_ma_run(unsigned sequence);
void lab_ma_schedule(unsigned sequence) {
    CHECK(pthread_self()==initial && !main_running && !lab_lang_pending());
    dispatch_async(&main_lane,^{ lab_ma_run(sequence); });
}
#endif

#ifdef LAB_APPEARANCE
extern void lab_ap_deliver(unsigned);
void lab_ap_schedule_main(unsigned step) {
    CHECK(step<2 && pthread_self()==initial && !main_running && !lab_lang_pending());
    dispatch_async(&main_lane,^{ lab_ap_deliver(step); });
}
#endif

#ifdef LAB_CONTROLLER_LIFETIME
// The terminal reference was consumed on the worker. Pass only the raw
// context to the main lane. It remains allocated until its own dealloc send.
void lab_ui_enqueue_dealloc(Counter *obj) {
    CHECK(pthread_self()!=initial && obj);
    dispatch_async(&main_lane,^{
        CHECK(lab_lang_running());
        objc_msgSend(obj,"dealloc",0);
    });
}
void lab_ui_release_on_worker(Counter *obj) {
    CHECK(pthread_self()==initial && !main_running && !lab_lang_pending());
    CHECK(shutdown_pool && !parallel_q->active && !parallel_q->items_head && !launch_job);
    // Reuse the guest's existing one-item executor and its stack/join checks.
    dispatch_async(parallel_q,^{
        CHECK(pthread_self()!=initial);
        objc_release(obj);
    });
    lab_hb_drain();
}
#endif
