// An independent scale process publishes a Mach send right through the
// supervisor. The client never waits for a reply inside a send operation.
#include "../../../xpc/channel.h"
#include "../../reuse.h"

enum { rpc_deadline=41,rpc_abandoned=0107 }; // MACH_NOTIFY_SEND_ONCE
typedef struct {
    EventLoop loop;
    Port directory,service;
    uint32_t client,manager,provider;
    unsigned generation,pending,completed,timed_out,late,retries,results;
} RpcClient;

#ifdef LAB_CHANNEL
#include "mach_channel.h"
#include "mach_channel_lab.h"
#endif

#ifdef LAB_XPC_DATA
void run_xpc_data(RpcClient *);
#ifdef LAB_VALUES
void run_xpc_values(RpcClient *);
#ifdef LAB_ENDPOINTS
void run_xpc_endpoints(RpcClient *);
#endif
#endif
#endif
static void rpc_lookup(RpcClient *c) {
    CHECK(!c->service && c->generation<2);
    Body b={.name=SCALE_NAME,.pid=c->client,.serial=++c->generation};
    Wire w;
    encode(&w,(Header){COPY_SEND|(MAKE_ONCE<<8),0,c->directory,c->loop.inbox,0,LOOKUP},b,0,0);
    CHECK(!message(&w.buf,SEND|QUEUE_CALL,0));
}
static void rpc_send(RpcClient *c,unsigned serial) {
    CHECK(serial>=1 && serial<=5 && c->service);
    Dict d;
    reset_dict(&d);
    if(serial==5) {
        CHECK(put_text(&d,"op","stop"));
    } else {
        unsigned bit=1u<<serial;
        CHECK(!((c->pending|c->completed)&bit));
        uint64_t tag=pack(serial,c->client);
        CHECK(put_text(&d,"name",SCALE_NAME) && put_text(&d,"op","run") &&
              put_number(&d,"value",20+serial) && put_number(&d,"tag",tag) &&
              put_data(&d,"blob",&tag,sizeof(tag)));
        c->pending|=bit;
    }
    Packet p;
    encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,c->service,c->loop.inbox,0,REQUEST_ID},
                &d,serial,0);
    CHECK(!message(&p.buf,SEND|QUEUE_CALL,0));
}
static void rpc_found(RpcClient *c,Wire *w) {
    Body b;
    const char name[24]=SCALE_NAME;
    CHECK(!c->service && !decode(w,&b,&c->service) && c->service);
    CHECK(b.serial==c->generation && b.code==OK && same_name(b.name,name));
    CHECK(b.value && b.value!=c->client && b.value!=b.pid && b.value!=c->provider);
    CHECK(!c->manager || c->manager==b.pid);
    c->manager=b.pid;
    c->provider=b.value;
    if(c->generation==1) {
        for(unsigned i=1;i<=3;i++) rpc_send(c,i);
    } else {
        CHECK(c->generation==2 && c->retries==1 && !c->pending);
        rpc_send(c,4);
    }
}
static void rpc_result(RpcClient *c,const Envelope *e) {
    const Dict *d=&e->dict;
    uint64_t calls;
    CHECK(!e->port && is_bool(d,"ok",1) && get_number(d,"calls",&calls));
    unsigned serial=e->serial;
    if(serial==5) {
        CHECK(c->generation==2 && c->completed==0x1e && !c->pending);
#ifdef LAB_CHANNEL
        CHECK(d->count==2 && calls==3);
#else
        CHECK(d->count==2 && calls==1);
#endif
        c->loop.done=true;
        return;
    }
    CHECK(serial>=1 && serial<=4 && d->count==6);
    uint64_t tag=pack(serial,c->client),echo,from,result;
    Slice blob;
    CHECK(get_number(d,"pid",&from) && from==c->provider &&
          get_number(d,"result",&result) && result==2*(20+serial) &&
          get_number(d,"tag",&echo) && echo==tag && get_field(d,"blob",DATA,&blob) &&
          blob.len==sizeof(tag) && equal_bytes(blob.data,&tag,sizeof(tag)));
    if(serial==3) {
        // The timeout has already delivered this request's only completion.
        CHECK(c->generation==1 && calls==3 && c->timed_out==1 && !c->late);
        CHECK(c->completed==(2|4|8) && c->pending==(1u<<4));
        c->late++;
        return;
    }
    unsigned bit=1u<<serial;
    CHECK((c->pending&bit) && !(c->completed&bit));
    c->pending&=~bit;
    c->completed|=bit;
    c->results++;
    if(c->generation==1) {
        CHECK(calls==c->results && ((serial==2 && calls==1) || (serial==1 && calls==2)));
        // The provider holds request 3 until the timeout callback submits 4.
        if(serial==1) loop_change(&c->loop,rpc_deadline,EVFILT_TIMER,EV_ADD|EV_ONESHOT,0,15);
    } else {
        CHECK(serial==4 && calls==1 && c->results==3);
#ifndef LAB_CHANNEL
        rpc_send(c,5);
#endif
    }
}
static void rpc_receive(RpcClient *c) {
    union { Wire wire; Packet packet; } in;
    CHECK(!message(&in.wire.buf,0,c->loop.inbox));
    Header h=in.wire.buf.h;
    CHECK(h.local==c->loop.inbox && !h.remote && !h.voucher);
    if(h.id==LOOKUP+100) {
        rpc_found(c,&in.wire);
        return;
    }
    CHECK(!(h.bits&COMPLEX) && c->service);
    if(h.id==rpc_abandoned) {
        // No serial in this notification. Only a single unanswered job
        // remains, and doubling that input is safe to retry once.
        CHECK(h.size==sizeof(Header) && c->generation==1 && !c->retries &&
              c->late==1 && c->pending==(1u<<4));
        CHECK(!drop_send(c->service));
        c->service=0;
        c->pending=0;
        c->retries++;
        rpc_lookup(c);
        return;
    }
    Envelope reply;
    CHECK(h.id==RESPONSE_ID && decode_dict(&in.packet,&reply));
    rpc_result(c,&reply);
}

void run_rpc_loop(void) {
    RpcClient state={.client=my_pid()};
    RpcClient *c=&state;
    EventLoop *loop=&c->loop;
    Port reply=reply_port();
    CHECK(reply && !bootstrap(reply,&c->directory,0) && !drop_receive(reply));
    loop->inbox=allocate_port();
    loop->fd=syscall6(loop_kqueue,0,0,0,0,0,0);
    CHECK(loop->fd>=0 && loop->inbox);
    loop_change(loop,loop->inbox,EVFILT_MACHPORT,EV_ADD,0,0);
    uint64_t ready=pack(LOOKUP,c->client);
    CHECK(fd_transfer(REPORT,&ready,sizeof(ready),1));
    rpc_lookup(c);
    unsigned events=0,extra_blocks=0;
    while(!loop->done) {
        CHECK(++events<=9);
        struct kevent event=loop_wait(loop);
        bool timer=event.filter==EVFILT_TIMER;
        if(timer) CHECK(event.ident==rpc_deadline && event.data>0);
        else CHECK(event.filter==EVFILT_MACHPORT && event.ident==loop->inbox && event.data==loop->inbox);
        dispatch_async(&main_lane,^{
            CHECK(main_running && pthread_self()==initial);
            if(timer) {
                CHECK(c->pending==(1u<<3) && c->completed==(2|4) && !c->timed_out);
                c->pending=0;
                c->completed|=1u<<3;
                c->timed_out++;
                rpc_send(c,4);
            } else rpc_receive(c);
        });
        CHECK(loop_drain()==1);
#ifdef LAB_CHANNEL
        if(c->results==3 && !loop->done && !c->pending) {
            CHECK(!extra_blocks && disposed==24);
            run_mach_channel(c);
#ifdef LAB_XPC_DATA
            run_xpc_data(c);
#ifdef LAB_VALUES
            run_xpc_values(c);
#endif
#endif
            extra_blocks=disposed-24;
            CHECK(extra_blocks);
            rpc_send(c,5);
        }
#endif
    }
    CHECK(events==9 && disposed==25+extra_blocks && c->timed_out==1 && c->late==1 && c->retries==1);
    loop_empty(loop);
    loop_change(loop,loop->inbox,EVFILT_MACHPORT,EV_DELETE,0,0);
    CHECK(!drop_receive(loop->inbox) && !drop_send(c->service));
#ifdef LAB_ENDPOINTS
    c->service=0;
    run_xpc_endpoints(c);
#endif
    CHECK(!drop_send(c->directory));
    CHECK(!syscall6(SYS_close,loop->fd,0,0,0,0,0));
}
