// One kqueue watches a timer, an in-task Mach receive right and a worker
// signal. All three sources deliver captured blocks on the main lane.
#include <sys/event.h>
#include "../../../mach/ports.h"

enum { loop_kqueue=362,loop_kevent=363,loop_timer=31,loop_signal=32,
       loop_cancel=33,loop_first=7101,loop_second=7102 };
typedef struct {
    int fd;
    Port inbox;
    unsigned sent,delivered,timers;
    bool done;
} EventLoop;
_Static_assert(sizeof(struct kevent)==32,"XNU kevent ABI");

static void loop_change(EventLoop *loop,uintptr_t id,short filter,unsigned flags,
                        unsigned notes,long data) {
    struct kevent event;
    EV_SET(&event,id,filter,flags,notes,data,loop);
    CHECK(!syscall6(loop_kevent,loop->fd,(long)&event,1,0,0,0));
}
static void loop_empty(EventLoop *loop) {
    struct timespec now={0,0};
    struct kevent event;
    CHECK(!syscall6(loop_kevent,loop->fd,0,0,(long)&event,1,(long)&now));
}
static void loop_timer_arm(EventLoop *loop) {
    loop_change(loop,loop_timer,EVFILT_TIMER,EV_ADD|EV_ONESHOT,0,12);
}
static void loop_send_pair(void *ctx) {
    EventLoop *loop=ctx;
    CHECK(pthread_self()!=initial);
    for(unsigned id=loop_first;id<=loop_second;id++) {
        Buffer packet;
        packet.h=(Header){MAKE_SEND,sizeof(Header),loop->inbox,0,0,id};
        CHECK(!message(&packet,SEND|QUEUE_CALL,0));
    }
    publish(&loop->sent,1);
}
static unsigned loop_receive(EventLoop *loop) {
    Buffer packet;
    CHECK(!message(&packet,0,loop->inbox));
    CHECK(packet.h.local==loop->inbox && !packet.h.remote && !packet.h.voucher);
    CHECK(packet.h.size==sizeof(Header) && !(packet.h.bits&COMPLEX));
    return packet.h.id;
}
static void loop_post_batch(void *);
static __attribute__((noinline)) void loop_post(EventLoop *loop,unsigned index,long value) {
    dispatch_async(&main_lane,^{
        CHECK(pthread_self()==initial && main_running && index==loop->delivered);
        loop->delivered++;
        switch(index) {
            case 0:
                // A delayed read can count several intervals in one event.
                CHECK(value>0);
                dispatch_async_f(serial_q,loop,loop_send_pair);
                break;
            case 1:
                // EV_DISPATCH disabled the source. Even with another message
                // queued, only the rearmed timer should be visible.
                CHECK(value==loop_first && await_phase(&loop->sent,1));
                loop_empty(loop);
                loop_timer_arm(loop);
                break;
            case 2:
                CHECK(value>0);
                loop_change(loop,loop->inbox,EVFILT_MACHPORT,EV_ENABLE,0,0);
                break;
            case 3:
                CHECK(value==loop_second);
                dispatch_async_f(serial_q,loop,loop_post_batch);
                break;
            case 4:
                CHECK(value==104);
                break;
            case 5:
                CHECK(value==105);
                loop->done=true;
                break;
            default: stop(__LINE__);
        }
    });
}
static void loop_post_batch(void *ctx) {
    EventLoop *loop=ctx;
    CHECK(pthread_self()!=initial);
    loop_post(loop,4,104);
    loop_post(loop,5,105);
    loop_change(loop,loop_signal,EVFILT_USER,0,NOTE_TRIGGER,0);
}

static struct kevent loop_wait(EventLoop *loop) {
    struct timespec limit={5,0};
    struct kevent event;
    CHECK(syscall6(loop_kevent,loop->fd,0,0,(long)&event,1,(long)&limit)==1);
    CHECK(!(event.flags&(EV_ERROR|EV_EOF)) && event.udata==loop);
    return event;
}
static unsigned loop_drain(void) {
    // Snapshot the batch while holding the scheduler lock. A callback
    // can cause a worker to queue the next batch before this one ends.
    lock();
    dispatch_continuation_t last=main_lane.items_tail;
    CHECK(last);
    unsigned count=0;
    bool final;
    do {
        final=main_lane.items_head==last;
        run_main_block(&main_lane);
        count++;
    } while(!final);
    unlock();
    return count;
}

void run_event_loop(void) {
    EventLoop state={.fd=syscall6(loop_kqueue,0,0,0,0,0,0),.inbox=allocate_port()};
    EventLoop *loop=&state;
    CHECK(pthread_self()==initial && loop->fd>=0 && loop->inbox);
    loop_change(loop,loop->inbox,EVFILT_MACHPORT,EV_ADD|EV_DISPATCH,0,0);
    loop_change(loop,loop_signal,EVFILT_USER,EV_ADD|EV_CLEAR,0,0);
    loop_change(loop,loop_cancel,EVFILT_TIMER,EV_ADD|EV_ONESHOT,0,2);
    loop_change(loop,loop_cancel,EVFILT_TIMER,EV_DELETE,0,0);
    loop_empty(loop);
    loop_timer_arm(loop);
    unsigned events=0;
    while(!loop->done) {
        CHECK(++events<=5);
        struct kevent event=loop_wait(loop);
        switch(event.filter) {
            case EVFILT_TIMER:
                CHECK(event.ident==loop_timer && loop->timers<2);
                loop_post(loop,2*loop->timers++,event.data);
                break;
            case EVFILT_MACHPORT: {
                CHECK(event.ident==loop->inbox && event.data==loop->inbox);
                unsigned id=loop_receive(loop);
                CHECK(id==loop_first || id==loop_second);
                loop_post(loop,id==loop_first ? 1 : 3,id);
                break;
            }
            case EVFILT_USER:
                CHECK(event.ident==loop_signal);
                break;
            default: stop(__LINE__);
        }
        CHECK(loop_drain()==(event.filter==EVFILT_USER ? 2 : 1));
    }
    CHECK(events==5 && loop->timers==2);
    lock();
    while(retired<40) wait_for(&changed);
    CHECK(!main_lane.items_head && !main_lane.items_tail && !main_lane.active);
    CHECK(retired==40 && disposed==16 && loop->delivered==6 && main_lane.base.refs==1);
    unlock();
    loop_change(loop,loop->inbox,EVFILT_MACHPORT,EV_ENABLE,0,0);
    loop_empty(loop);
    loop_change(loop,loop->inbox,EVFILT_MACHPORT,EV_DELETE,0,0);
    loop_change(loop,loop_signal,EVFILT_USER,EV_DELETE,0,0);
    CHECK(!drop_receive(loop->inbox) && !syscall6(SYS_close,loop->fd,0,0,0,0,0));
}

#ifdef LAB_EVENTS
// Bounded default-mode source for the UIApplication _run experiment.
// Reuse the same XNU kevent ABI and five-second timeout as the loop tests.
static EventLoop ui_source;
void lab_ev_open_source(void) {
    CHECK(pthread_self()==initial && !ui_source.done);
    ui_source=(EventLoop){.fd=syscall6(loop_kqueue,0,0,0,0,0,0),.done=true};
    CHECK(ui_source.fd>=0);
    loop_change(&ui_source,loop_signal,EVFILT_USER,EV_ADD|EV_CLEAR,0,0);
    loop_change(&ui_source,loop_cancel,EVFILT_TIMER,EV_ADD|EV_ONESHOT,0,12);
    loop_change(&ui_source,loop_cancel,EVFILT_TIMER,EV_DELETE,0,0);
    loop_empty(&ui_source);
}
unsigned lab_ev_next_source(unsigned index) {
    CHECK(pthread_self()==initial && ui_source.done && index==ui_source.delivered && index<3);
    if(index==1) loop_change(&ui_source,loop_signal,EVFILT_USER,0,NOTE_TRIGGER,0);
    else loop_timer_arm(&ui_source);
    struct kevent e=loop_wait(&ui_source);
    if(index==1) CHECK(e.filter==EVFILT_USER && e.ident==loop_signal);
    else CHECK(e.filter==EVFILT_TIMER && e.ident==loop_timer && e.data>0);
    ui_source.delivered++;
    return e.ident;
}
#ifdef LAB_SCENE_QUEUE
// Carry each synthetic notification in its own guest Mach message. The user
// signal filter would coalesce repeated triggers and hide duplicate deliveries.
static unsigned scene_received;
void lab_scene_post(unsigned kind) {
    CHECK(pthread_self()==initial && ui_source.done && ui_source.delivered==3 && kind<4);
    if(!ui_source.inbox) {
        CHECK(!ui_source.sent);
        scene_received=0;
        ui_source.inbox=allocate_port();
        CHECK(ui_source.inbox);
        loop_change(&ui_source,ui_source.inbox,EVFILT_MACHPORT,EV_ADD|EV_DISPATCH,0,0);
    }
    Buffer packet;
    unsigned id=7200+4*ui_source.sent+kind;
    packet.h=(Header){MAKE_SEND,sizeof(Header),ui_source.inbox,0,0,id};
    CHECK(!message(&packet,SEND|QUEUE_CALL,0));
    ui_source.sent++;
}
unsigned lab_scene_receive(void) {
    CHECK(pthread_self()==initial && ui_source.inbox && scene_received<ui_source.sent);
    if(scene_received) loop_change(&ui_source,ui_source.inbox,EVFILT_MACHPORT,EV_ENABLE,0,0);
    struct kevent e=loop_wait(&ui_source);
    CHECK(e.filter==EVFILT_MACHPORT && e.ident==ui_source.inbox && e.data==ui_source.inbox);
    unsigned id=loop_receive(&ui_source);
    CHECK(id>=7200 && (id-7200)/4==scene_received);
    scene_received++;
    return (id-7200)%4;
}
#endif
#ifdef LAB_VISIBILITY
// Provide a bounded sampling interval for the host between lifecycle events.
// The queued mode keeps the UI source alive, with Mach delivery disabled during each callback.
void lab_visibility_tick(void) {
#ifdef LAB_SCENE_QUEUE
    CHECK(pthread_self()==initial && ui_source.done && ui_source.inbox && scene_received);
    loop_change(&ui_source,loop_timer,EVFILT_TIMER,EV_ADD|EV_ONESHOT,0,1200);
    struct kevent e=loop_wait(&ui_source);
    CHECK(e.filter==EVFILT_TIMER && e.ident==loop_timer && e.data>0);
#else
    CHECK(pthread_self()==initial && !ui_source.done);
    EventLoop timer={.fd=syscall6(loop_kqueue,0,0,0,0,0,0)};
    CHECK(timer.fd>=0);
    loop_change(&timer,loop_timer,EVFILT_TIMER,EV_ADD|EV_ONESHOT,0,1200);
    struct kevent e=loop_wait(&timer);
    CHECK(e.filter==EVFILT_TIMER && e.ident==loop_timer && e.data>0);
    CHECK(!syscall6(SYS_close,timer.fd,0,0,0,0,0));
#endif
}
#endif
void lab_ev_close_source(void) {
    CHECK(ui_source.done && ui_source.delivered==3);
#ifdef LAB_SCENE_QUEUE
    CHECK(scene_received==8 && ui_source.sent==scene_received && ui_source.inbox);
    loop_change(&ui_source,ui_source.inbox,EVFILT_MACHPORT,EV_ENABLE,0,0);
    loop_empty(&ui_source);
    loop_change(&ui_source,ui_source.inbox,EVFILT_MACHPORT,EV_DELETE,0,0);
    CHECK(!drop_receive(ui_source.inbox));
    ui_source.inbox=0;
#endif
    loop_empty(&ui_source);
    loop_change(&ui_source,loop_signal,EVFILT_USER,EV_DELETE,0,0);
    CHECK(!syscall6(SYS_close,ui_source.fd,0,0,0,0,0));
    ui_source.done=false;
}
#endif
