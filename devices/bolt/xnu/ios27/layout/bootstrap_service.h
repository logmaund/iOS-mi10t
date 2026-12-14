#include "bootstrap_api.h"

// A private worker with two outstanding jobs. Stop closes admission,
// while control messages can still finish work and observe its lifetime.
static int bs_worker(void) {
    Port reply=allocate_port(),bp=0,server=0,callback=0;
    if(!reply || bootstrap(reply,&bp,0) || bootstrap_check_in(bp,BS_WORK,&server) ||
       bootstrap_look_up2(bp,BS_ALIAS,&callback,0,0) || drop_send(bp)) return 182;
    Request jobs[2];
    os_transaction_t holds[2];
    for(unsigned i=0;i<2;i++) {
        Request *r=jobs+i;
        if(receive_request(server,r) || r->id!=bs_job || r->right ||
           r->body.serial!=i+1 || r->body.value!=21+i) return 183;
        holds[i]=os_transaction_create(i?"second":"first");
        if(!holds[i]) return 184;
    }
    // Keep one extra reference to the first token until its completion.
    os_transaction_t retained=bs_retain(holds[0]);
    Response ready;
    Body b={.name=BS_ALIAS,.serial=1,.value=bs_lifetime.live};
    if(!retained || call(callback,reply,bs_ready,b,0,&ready) || ready.right ||
       ready.body.code || ready.body.pid!=jobs[0].body.pid || ready.body.value!=2 ||
       drop_receive(reply) || drop_send(callback)) return 185;
    while(!bs_should_exit()) {
        Request r;
        if(receive_request(server,&r) || r.right || r.body.pid!=ready.body.pid) return 186;
        unsigned code=0;
        if(r.id==bs_drain) bs_lifetime.draining=1;
        else if(r.id==bs_job) {
            if(os_transaction_create("late")) return 187;
            code=bs_active;
        } else if(r.id==bs_finish) {
            unsigned i=r.body.value-1;
            if(i>=2 || !holds[i] || !bs_lifetime.draining ||
               answer(&jobs[i],OK,jobs[i].body.value*2,0) || !bs_release(holds[i])) return 188;
            holds[i]=NULL;
            if(!i) {
                if(bs_should_exit() || !bs_release(retained)) return 189;
                retained=NULL;
            }
        } else if(r.id!=bs_status) return 190;
        if(answer(&r,code,bs_lifetime.live,0)) return 191;
    }
    return holds[0] || holds[1] || retained || drop_receive(server) ? 192 : 0;
}
