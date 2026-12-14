// Use real Mach receive rights. Controlling the peer lets the test put
// exactly two replies on the wire and hold the other two through cancel.
enum { mq_request_id=8410,mq_answer_id=8420 };
typedef struct {
    DMRoute route;
    Port reply,held;
    unsigned index,entered,done;
    LabThread *thread;
} MQJob;
typedef struct {
    MQJob jobs[4];
    dispatch_queue_t q[2];
    Port peer;
    unsigned connected,accepted,detached,canceled,closed;
    unsigned timer_entered,timer_release,timer_done,timer_closed;
} MQTrial;

static void mq_answer(void *ctx,DMReason reason,DMMessage m) {
    MQTrial *t=ctx;
    MQJob *job=m->context;
    unsigned i=job->index;
    CHECK(i<4 && job==t->jobs+i && job->route.target==t->q[i%2]);
    CHECK(pthread_self()!=initial && !job->done && job->reply && job->reply==m->packet.buf.h.local);
    if(i<2) {
        CHECK(reason==dm_received && m->packet.buf.h.id==mq_answer_id+i);
        job->thread=pthread_self();
        publish(&job->entered,1);
        CHECK(await_phase(&t->jobs[1-i].entered,1));
        CHECK(t->jobs[1-i].thread!=job->thread);
    } else {
        CHECK(reason==dm_lost && job->held && !m->packet.buf.h.id);
        CHECK(t->jobs[i-2].done==1);
    }
    CHECK(!drop_receive(job->reply));
    job->done=i<2?1:2;
}
static void mq_channel_event(void *ctx,DMReason reason,DMMessage m,int error) {
    MQTrial *t=ctx;
    CHECK(!error && main_running);
    switch(reason) {
    case dm_connected:
        CHECK(!t->connected && !m);
        t->connected++;
        break;
    case dm_disconnected:
        CHECK(!t->detached && m && m->packet.buf.h.remote==t->peer && !drop_send(t->peer));
        t->detached++;
        break;
    case dm_canceled:
        CHECK(t->detached==1 && !t->canceled && !m);
        for(unsigned i=0;i<4;i++) CHECK(t->jobs[i].done==(i<2?1:2));
        t->canceled++;
        break;
    default: stop(__LINE__);
    }
}
static void mq_accept(void *ctx) {
    MQTrial *t=ctx;
    Buffer packet;
    CHECK(pthread_self()!=initial && t->accepted<4 && !message(&packet,0,t->peer));
    Header h=packet.h;
    CHECK(h.id==mq_request_id+t->accepted && h.size==sizeof(Header));
    CHECK(h.local==t->peer && h.remote && (h.bits&31)==ONCE);
    t->jobs[t->accepted++].held=h.remote;
}
static void mq_close_peer(void *ctx) {
    MQTrial *t=ctx;
    CHECK(t->accepted==4 && !t->closed && !drop_receive(t->peer));
    t->closed++;
}
static void mq_submit(DMChannel c,MQJob *job,bool expect_sent) {
    Header h={COPY_SEND|(MAKE_ONCE<<8),sizeof(Header),0,job->reply,0,mq_request_id+job->index};
    DMMessage m=dispatch_mach_msg_create(&h,sizeof(h),0,NULL);
    CHECK(m);
    m->context=job;
    DMReason result;
    int error;
    dispatch_mach_send_with_result_and_async_reply_4libxpc(c,m,0,0,&result,&error);
    CHECK(!error && result==(expect_sent?dm_sent:dm_unsent));
    dm_release(m);
}
static void mq_respond(DMChannel c,MQJob *job) {
    Buffer b;
    b.h=(Header){ONCE,sizeof(Header),job->held,0,0,mq_answer_id+job->index};
    CHECK(job->held && !message(&b,SEND|QUEUE_CALL,0));
    job->held=0;
    dm_poll(c);
    CHECK(!dm_find(c,job->reply));
}
static void mq_timer(MQTrial *t) {
    MQSource timer=dispatch_source_create(&_dispatch_source_type_timer,0,0,t->q[0]);
    CHECK(timer && !dispatch_source_get_handle(timer));
    dispatch_source_set_timer(timer,DISPATCH_TIME_NOW,DISPATCH_TIME_FOREVER,0);
    dispatch_source_set_event_handler(timer,^{
        CHECK(pthread_self()!=initial && !t->timer_done);
        publish(&t->timer_entered,1);
        CHECK(await_phase(&t->timer_release,1));
        t->timer_done++;
    });
    dispatch_source_set_mandatory_cancel_handler(timer,^{
        CHECK(t->timer_done==1 && !t->timer_closed);
        t->timer_closed++;
    });
    dispatch_activate(timer);
    mq_poll(timer);
    CHECK(await_phase(&t->timer_entered,1));
    dispatch_source_cancel(timer);
    dispatch_source_cancel(timer);
    CHECK(!t->timer_closed);
    publish(&t->timer_release,1);
    mq_drain(t->q[0]);
    CHECK(t->timer_done==1 && t->timer_closed==1);
    dispatch_release(timer);
}
void run_mach_queues(void) {
    MQTrial trial={.peer=allocate_port()};
    MQTrial *t=&trial;
    CHECK(!dm_live && t->peer && !trap8(-21,self_task(),t->peer,t->peer,MAKE_SEND,0,0,0,0));
    char label[]="even";
    t->q[0]=dispatch_queue_create(label,NULL);
    t->q[1]=dispatch_queue_create("odd",NULL);
    label[0]='X';
    CHECK(t->q[0] && t->q[1] && dispatch_queue_get_label(t->q[0])[0]=='e');
#ifdef LAB_SCHEDULING
    dispatch_queue_t spare[lane_count-4];
    for(unsigned i=0;i<lane_count-4;i++) {
        spare[i]=dispatch_queue_create("spare",NULL);
        CHECK(spare[i]);
    }
#endif
    CHECK(!dispatch_queue_create("full",NULL));
#ifdef LAB_SCHEDULING
    for(unsigned i=0;i<lane_count-4;i++) dispatch_release(spare[i]);
#endif
    MQSource rx=dispatch_source_create(&_dispatch_source_type_mach_recv,t->peer,0,t->q[0]);
    CHECK(rx && dispatch_source_get_handle(rx)==t->peer);
    dispatch_set_context(rx,t);
    CHECK(dispatch_get_context(rx)==t);
    dispatch_source_set_event_handler_f(rx,mq_accept);
    dispatch_source_set_mandatory_cancel_handler_f(rx,mq_close_peer);
    dispatch_activate(rx);
    DMChannel c=dispatch_mach_create_4libxpc("batch",&main_lane,t,mq_channel_event);
    dispatch_mach_connect(c,0,t->peer,NULL);
    CHECK(loop_drain()==1 && t->connected==1);
    for(unsigned i=0;i<4;i++) {
        MQJob *j=t->jobs+i;
        j->route.target=t->q[i%2];
        j->index=i;
        j->reply=allocate_port();
        CHECK(j->reply);
        mq_submit(c,j,true);
        if(!i) mq_submit(c,j,false); // same reply port while slots remain
    }
    MQJob overflow={.route={t->q[0]},.reply=allocate_port(),.index=4};
    CHECK(overflow.reply && !dm_find(c,0));
    mq_submit(c,&overflow,false);
    CHECK(!dm_find(c,overflow.reply) && !drop_receive(overflow.reply));
    for(unsigned i=0;i<4;i++) {
        mq_poll(rx);
        mq_drain(t->q[0]);
        CHECK(t->accepted==i+1);
    }
    loop_empty(&rx->loop);
    dispatch_suspend(t->q[0]);
    dispatch_suspend(t->q[0]);
    mq_respond(c,t->jobs+1);
    CHECK(await_phase(&t->jobs[1].entered,1));
    mq_respond(c,t->jobs);
    dispatch_resume(t->q[0]);
    lock();
    CHECK(t->q[0]->suspended==1 && t->q[0]->items_head && !t->q[0]->active);
    unlock();
    dispatch_resume(t->q[0]);
    for(unsigned i=0;i<2;i++) mq_drain(t->q[i]);
    CHECK(c->workers==2 && loop_drain()==2 && !c->workers && !dm_live);
    CHECK(t->jobs[0].done==1 && t->jobs[1].done==1);

    // Hold one reply queue so the canceled event cannot overtake its last hook.
    dispatch_suspend(t->q[1]);
    dispatch_mach_cancel(c);
    dispatch_mach_cancel(c);
    mq_drain(t->q[0]);
    CHECK(loop_drain()==2 && t->detached==1 && !t->canceled && c->workers==1);
    dispatch_resume(t->q[1]);
    mq_drain(t->q[1]);
    CHECK(loop_drain()==1 && !t->canceled && !c->workers);
    CHECK(loop_drain()==1 && t->canceled==1 && !dm_live);
    dm_destroy(c);
    for(unsigned i=2;i<4;i++) CHECK(!drop_send(t->jobs[i].held));
    dispatch_source_cancel(rx);
    mq_drain(t->q[0]);
    CHECK(t->closed==1);
    dispatch_release(rx);
    mq_timer(t);
    for(unsigned i=0;i<2;i++) dispatch_release(t->q[i]);
    dispatch_queue_t reuse=dispatch_queue_create("reuse",NULL);
    CHECK(reuse && !reuse->suspended && reuse->base.refs==1);
    dispatch_release(reuse);
}
