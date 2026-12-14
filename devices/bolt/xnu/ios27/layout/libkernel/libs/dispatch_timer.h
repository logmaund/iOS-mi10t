// Uptime deadlines use the guest Mach timebase. Convert durations with
// rounding up and saturation without requiring 128-bit division helpers.
#define SCH_LIMIT ((1ULL<<62)-1)
static uint64_t sch_now(void) {
    uint64_t ticks;
    __asm__ volatile("isb\n\tmrs %0, cntvct_el0":"=r"(ticks)::"memory");
    return ticks;
}
static uint64_t sch_ticks(uint64_t ns) {
    struct { uint32_t numer,denom; } tb;
    CHECK(!trap8(-89,(long)&tb,0,0,0,0,0,0,0) && tb.numer && tb.denom);
    uint64_t whole=ns/tb.numer;
    if(whole>SCH_LIMIT/tb.denom) return SCH_LIMIT;
    uint64_t tail=((ns%tb.numer)*tb.denom+tb.numer-1)/tb.numer;
    uint64_t ticks=whole*tb.denom;
    return tail>=SCH_LIMIT-ticks?SCH_LIMIT:ticks+tail;
}
MQ_API dispatch_time_t dispatch_time(dispatch_time_t base,int64_t delta) {
    if(base==DISPATCH_TIME_NOW) base=sch_now();
    if(base>=SCH_LIMIT) return DISPATCH_TIME_FOREVER;
    uint64_t amount=sch_ticks(delta<0?0-(uint64_t)delta:(uint64_t)delta);
    if(delta<0) return amount>=base?1:base-amount;
    return amount>=SCH_LIMIT-base?DISPATCH_TIME_FOREVER:base+amount;
}
static void sch_arm(MQSource s) {
    CHECK(!s->registered && !s->canceled);
    if(s->deadline==DISPATCH_TIME_FOREVER) return;
    loop_change(&s->loop,1,EVFILT_TIMER,EV_ADD|EV_ONESHOT,
                NOTE_ABSOLUTE|NOTE_MACHTIME,(long)s->deadline);
    s->registered=true;
}
MQ_API void dispatch_source_set_timer(MQSource s,dispatch_time_t start,uint64_t interval,
                                      uint64_t leeway) {
    // This adapter requests the earliest permitted delivery from kqueue.
    (void)leeway;
    CHECK(s->type==&_dispatch_source_type_timer && pthread_self()==initial && interval);
    CHECK(start<SCH_LIMIT || start==DISPATCH_TIME_FOREVER);
    lock();
    CHECK(!s->canceled);
    if(s->registered) {
        loop_change(&s->loop,1,EVFILT_TIMER,EV_DELETE,0,0);
        s->registered=false;
    }
    s->generation++;
    s->deadline=start?start:sch_now();
    s->period=interval==DISPATCH_TIME_FOREVER?0:sch_ticks(interval);
    s->timer_set=true;
    if(s->active) sch_arm(s);
    unlock();
}
// Keep the original phase even when the owner misses several periods.
static uint64_t sch_next(uint64_t deadline,uint64_t now,uint64_t period) {
    CHECK(now>=deadline && deadline<SCH_LIMIT);
    if(!period) return DISPATCH_TIME_FOREVER;
    uint64_t count=(now-deadline)/period+1;
    if(count>(SCH_LIMIT-1-deadline)/period) return DISPATCH_TIME_FOREVER;
    return deadline+count*period;
}
static void sch_fired(MQSource s) {
    uint64_t now=sch_now();
    CHECK(s->registered && now>=s->deadline);
    s->registered=false;
    s->deadline=sch_next(s->deadline,now,s->period);
    sch_arm(s);
}
