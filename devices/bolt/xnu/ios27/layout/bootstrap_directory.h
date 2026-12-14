#include "bootstrap_wire.h"
typedef struct { char name[24]; Port port; unsigned owner,checked; } BSService;

static void bs_give_receiver(Request *req,BSService *slot) {
    Wire w;
    Body b=req->body;
    b.pid=my_pid();
    encode(&w,(Header){ONCE,0,req->to,0,0,req->id+100},b,slot->port,bs_move_receive);
    if(message(&w.buf,SEND|QUEUE_CALL,0)) finish(171);
    slot->checked=1;
}

// Keep the send right when the receive right moves to the service. Jobs
// sent before check-in stay queued on the same Mach port across the move.
static void bs_directory(unsigned client) {
    BSService slots[]={{BS_INBOX,allocate_port(),client,0},
                       {BS_WORK,allocate_port(),0,0},{BS_ALIAS,0,client,0}};
    for(unsigned i=0;i<2;i++)
        if(!slots[i].port || bs_make_send(slots[i].port)) finish(172);
    unsigned child_pid=0,reaped=0;
    for(;;) {
        Request req;
        if(receive_request(directory,&req) || req.body.code || req.body.value ||
           req.body.serial!=1 || (req.body.pid!=client && req.body.pid!=child_pid) ||
           !!req.right!=(req.id==bs_register)) finish(173);
        BSService *slot=NULL;
        for(unsigned i=0;i<3;i++)
            if(same_name(req.body.name,slots[i].name)) slot=&slots[i];
        unsigned code=0,value=0;
        Port result=0;
        if(req.id==bs_lookup) {
            if(!slot || !slot->port) code=bs_unknown;
            else result=slot->port;
        } else if(req.id==bs_checkin) {
            if(!slot || !slot->port) code=bs_unknown;
            else if(slot->checked) code=bs_active;
            else if(slot->owner!=req.body.pid) code=bs_denied;
            else {
                bs_give_receiver(&req,slot);
                continue;
            }
        } else if(req.id==bs_register) {
            if(!slot || slot->owner!=req.body.pid) code=bs_denied;
            else if(slot->port) code=bs_exists;
            else {
                slot->port=req.right;
                slot->checked=1;
            }
            if(code && drop_send(req.right)) finish(174);
        } else if(req.id==bs_info) {
            for(unsigned i=0;i<3;i++) if(slots[i].port) value|=1u<<i;
        } else if(req.id==bs_start) {
            if(req.body.pid!=client || child_pid || !slots[0].checked ||
               !slots[2].port || slot!=&slots[1]) finish(175);
            int child;
            long pid=syscall_fork(&child);
            if(pid<0) finish(176);
            if(child) {
                const char *args[]={"/bin/rpc_scale","bootstrap","work","drain",NULL},*env[]={NULL};
                syscall6(EXECVE,(long)args[0],(long)args,(long)env,0,0,0);
                finish(177);
            }
            value=child_pid=slots[1].owner=(unsigned)pid;
        } else if(req.id==bs_wait) {
            int status;
            if(req.body.pid!=client || !child_pid || reaped || !slots[1].checked ||
               syscall6(WAIT4,child_pid,(long)&status,0,0,0,0)!=child_pid || status ||
               drop_send(slots[1].port)) finish(178);
            slots[1].port=0;
            value=child_pid;
            reaped=1;
        } else if(req.id==bs_done) {
            if(!reaped || req.body.pid!=client || drop_send(slots[0].port) ||
               drop_send(slots[2].port) || answer(&req,0,0,0)) finish(179);
            return;
        } else finish(180);
        if(answer(&req,code,value,result)) finish(181);
    }
}
