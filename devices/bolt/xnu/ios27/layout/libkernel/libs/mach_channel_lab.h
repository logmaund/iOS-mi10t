// Exercise the scale process, then reconnect to a local peer so the test
// controls exactly when a right is handed off, replied to or abandoned.
enum { peer_first=8171, peer_question, peer_answer, peer_hold };
// A batch and its first job may share an address. Use a common leading
// field and select the callback by queue, never by pointer identity.
typedef struct { dispatch_queue_t target; } DMRoute;
typedef struct {
    DMRoute route;
    RpcClient *rpc;
    DMChannel channel;
    Port peer,reply,held;
    unsigned connected,barriers,steps,disconnected,canceled,async,lost,inline_sent;
    unsigned checkins,handoffs,deferred;
} DMTrial;

static DMMessage dm_job(DMTrial *t,unsigned serial,Port local) {
    Packet p;
    Dict d;
    reset_dict(&d);
    uint64_t tag=pack(serial,t->rpc->client);
    CHECK(put_text(&d,"name",SCALE_NAME) && put_text(&d,"op","run") &&
          put_number(&d,"value",20+serial) && put_number(&d,"tag",tag) &&
          put_data(&d,"blob",&tag,sizeof(tag)));
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,0,local,0,REQUEST_ID},&d,serial,0);
    DMMessage m=dispatch_mach_msg_create(&p.buf.h,p.buf.h.size,0,NULL);
    CHECK(m);
    m->context=t;
    return m;
}
static void dm_answer(DMTrial *t,DMMessage m,unsigned serial) {
    Envelope e;
    size_t n;
    Header *h=dispatch_mach_msg_get_msg(m,&n);
    CHECK(n==h->size && h->id==RESPONSE_ID && !h->remote);
    CHECK(decode_dict(&m->packet,&e) && !e.port && e.serial==serial);
    uint64_t pid,result,calls,tag;
    Slice blob;
    CHECK(is_bool(&e.dict,"ok",1) && get_number(&e.dict,"pid",&pid) && pid==t->rpc->provider &&
          get_number(&e.dict,"result",&result) && result==2*(20+serial) &&
          get_number(&e.dict,"calls",&calls) && calls==serial-4 &&
          get_number(&e.dict,"tag",&tag) && tag==pack(serial,t->rpc->client) &&
          get_field(&e.dict,"blob",DATA,&blob) && blob.len==8 && equal_bytes(blob.data,&tag,8));
}
static bool dm_direct(void *ctx,DMReason reason,DMMessage m,int error) {
    DMTrial *t=ctx;
    CHECK(!error);
    if(reason!=dm_sent) return false;
    if(m->packet.buf.h.id==REQUEST_ID) {
        CHECK(main_running && t->barriers==2 && !t->deferred && m->context==t);
        t->deferred++;
        return true;
    }
    CHECK(m->packet.buf.h.id==peer_first && !t->inline_sent);
    t->inline_sent++;
    return true;
}
static dispatch_queue_t dm_reply_queue(void *ctx) {
    CHECK(ctx);
    return ((DMRoute *)ctx)->target;
}
static bool dm_no_signal(void *ctx) {
    CHECK(ctx);
    return false;
}
#ifdef LAB_QUEUES
#include "queue_sources_lab.h"
#endif
static void dm_async_answer(void *ctx,DMReason reason,DMMessage m) {
#ifdef LAB_QUEUES
    if(dm_reply_queue(m->context)!=&main_lane) { mq_answer(ctx,reason,m); return; }
#endif
    DMTrial *t=ctx;
    Header *h=dispatch_mach_msg_get_msg(m,NULL);
    CHECK(main_running && m->context==t && t->reply && h->local==t->reply);
    if(reason==dm_lost) {
        CHECK(t->held && !t->lost && !t->canceled && t->async==2);
        t->lost++;
    } else {
        CHECK(reason==dm_received);
        if(!t->async) dm_answer(t,m,7);
        else CHECK(t->async==1 && t->handoffs==2 && h->id==peer_answer);
        t->async++;
    }
    CHECK(!drop_receive(t->reply));
    t->reply=0;
}
static void dm_forward(void *ctx) {
    DMTrial *t=ctx;
    CHECK(main_running && !t->handoffs && t->held);
    t->handoffs++;
    dispatch_mach_handoff_reply(&main_lane,t->held,^{
        CHECK(main_running && t->handoffs==1 && t->held);
        DMMessage reply=dm_right(t->held,0);
        Header *h=dispatch_mach_msg_get_msg(reply,NULL);
        h->bits=ONCE;
        h->id=peer_answer;
        DMReason result;
        int err;
        dispatch_mach_send_with_result(t->channel,reply,0,0,&result,&err);
        CHECK(result==dm_sent && !err);
        dm_release(reply);
        t->held=0;
        t->handoffs++;
    });
}
static void dm_event(void *ctx,DMReason reason,DMMessage m,int error) {
    DMTrial *t=ctx;
    CHECK(main_running && !error && !t->canceled);
    Header *h=m?dispatch_mach_msg_get_msg(m,NULL):NULL;
    switch(reason) {
    case dm_connected:
        CHECK(!h && !t->connected);
        t->connected++;
        break;
    case dm_barrier:
        CHECK(!h && t->steps==t->barriers+1);
        t->barriers++;
        break;
    case dm_received:
        CHECK(h && h->local==t->peer);
        if(h->id==peer_first) {
            CHECK(!h->remote && !t->checkins);
            t->checkins++;
        } else {
            CHECK(t->checkins==1 && h->remote && !t->held && (h->bits&31)==ONCE);
            t->held=h->remote;
            if(h->id==peer_question)
                dispatch_mach_handoff_reply_f(&main_lane,t->held,t,dm_forward);
            else CHECK(h->id==peer_hold && t->handoffs==2);
        }
        break;
    case dm_disconnected:
        CHECK(h && t->disconnected<3);
        if(h->remote) {
            CHECK(!h->local && h->remote==(t->disconnected?t->peer:t->rpc->service));
            CHECK(!drop_send(h->remote));
        } else CHECK(t->disconnected==2 && h->local==t->peer && !drop_receive(h->local));
        t->disconnected++;
        break;
    case dm_canceled:
        CHECK(!h && t->lost==1 && t->disconnected==3 && !t->reply);
        t->canceled++;
        break;
    default: stop(__LINE__);
    }
}
static void dm_step(void *ctx) {
    DMTrial *t=ctx;
    CHECK(main_running && t->steps==t->barriers && (t->steps==1 || t->steps==2));
    if(t->steps==2) CHECK(t->async==1);
    t->steps++;
}
static void dm_request(DMTrial *t,unsigned id) {
    CHECK(!t->reply);
    t->reply=allocate_port();
    CHECK(t->reply);
    DMMessage m;
    if(id==7) m=dm_job(t,id,t->reply);
    else {
        Header *h;
        m=dispatch_mach_msg_create(NULL,sizeof(Header),0,&h);
        CHECK(m && h==dispatch_mach_msg_get_msg(m,NULL));
        *h=(Header){COPY_SEND|(MAKE_ONCE<<8),sizeof(Header),0,t->reply,0,id};
        m->context=t;
    }
    DMReason result;
    int err;
    dispatch_mach_send_with_result_and_async_reply_4libxpc(t->channel,m,0,0,&result,&err);
    CHECK(result==(id==7?dm_deferred:dm_sent) && !err && dm_find(t->channel,t->reply));
    dm_release(m);
}

void run_mach_channel(RpcClient *rpc) {
    static DMHooks hooks;
    hooks=(DMHooks){3,dm_direct,dm_reply_queue,dm_async_answer,dm_no_signal};
    dispatch_mach_hooks_install_4libxpc(&hooks);
    DMTrial trial={.route={&main_lane},.rpc=rpc,.peer=allocate_port()};
    DMTrial *t=&trial;
    CHECK(t->peer && !dm_live && !dispatch_mach_msg_create(NULL,sizeof(Header)-1,0,NULL));
    CHECK(!dispatch_mach_msg_create(NULL,sizeof(Packet)+1,0,NULL));
    // One extra send reference so RPC can still use its own right at shutdown.
    CHECK(!trap8(MOD_REFS,self_task(),rpc->service,0,1,0,0,0,0));
    CHECK(!trap8(-21,self_task(),t->peer,t->peer,MAKE_SEND,0,0,0,0));
    DMChannel c=dispatch_mach_create_4libxpc("scale",&main_lane,t,dm_event);
    t->channel=c;
    dispatch_mach_connect(c,t->peer,rpc->service,NULL);
    CHECK(!t->connected && loop_drain()==1 && t->connected==1);
    DMMessage job=dm_job(t,6,0);
    DMReason result;
    int err;
    DMMessage answer=dispatch_mach_send_with_result_and_wait_for_reply(c,job,0,0,&result,&err);
    CHECK(result==dm_sent && !err && answer);
    dm_release(job);
    dm_answer(t,answer,6);
    dm_release(answer);
    dispatch_mach_send_barrier(c,^{
        CHECK(main_running && !t->steps);
        t->steps++;
    });
    dispatch_mach_send_barrier_f(c,t,dm_step);
    dm_request(t,7);
    CHECK(!t->steps && !t->deferred && c->queued==1 && dm_live==1);
    loop_empty(&c->events);
    CHECK(loop_drain()==3 && t->barriers==2 && !c->fences && !c->queued);
    CHECK(!t->async && t->deferred==1 && !dm_live);
    dm_poll(c);
    dispatch_mach_receive_barrier_f(c,t,dm_step);
    CHECK(!t->async && loop_drain()==2 && t->async==1 && t->barriers==3);

    Header first={COPY_SEND,sizeof(Header),t->peer,0,0,peer_first};
    DMMessage checkin=dispatch_mach_msg_create(&first,sizeof(first),0,NULL);
    first.id=0;
    dispatch_mach_reconnect(c,t->peer,checkin);
    dm_release(checkin);
    CHECK(dispatch_mach_get_checkin_port(c)==t->peer && loop_drain()==1 && t->disconnected==1);
    loop_empty(&c->events);
    dm_request(t,peer_question);
    CHECK(t->inline_sent==1);
    dm_poll(c);
    CHECK(loop_drain()==1 && t->checkins==1);
    dm_poll(c);
    CHECK(loop_drain()==1 && !t->handoffs && t->held);
    CHECK(loop_drain()==1 && t->handoffs==1);
    CHECK(loop_drain()==1 && t->handoffs==2 && !t->held);
    dm_poll(c);
    CHECK(loop_drain()==1 && t->async==2 && !t->reply);

    // Hold the peer's send-once right across cancel. No timer race.
    dm_request(t,peer_hold);
    dm_poll(c);
    CHECK(loop_drain()==1 && t->held && dm_find(c,t->reply) && !t->lost);
    dispatch_mach_cancel(c);
    dispatch_mach_cancel(c);
    CHECK(dispatch_mach_get_checkin_port(c)==UINT32_MAX && !t->lost);
    DMMessage blocked=dm_right(0,0);
    dispatch_mach_send_with_result(c,blocked,0,0,&result,&err);
    CHECK(result==dm_unsent && !err);
    dm_release(blocked);
    CHECK(loop_drain()==4 && t->lost==1 && t->canceled==1 && t->async==2);
    CHECK(!drop_send(t->held) && !dm_live && !dm_handoff_port);
    dm_destroy(c);
#ifdef LAB_QUEUES
    run_mach_queues();
#endif
}
