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
