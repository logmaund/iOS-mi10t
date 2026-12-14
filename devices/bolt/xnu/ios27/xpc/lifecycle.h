#pragma once
#include "../mach/guest.h"
#include "channel.h"

typedef struct {
    const char *name,*kind,*program;
    uint32_t pid,starts;
    Port endpoint;
} Service;

static Port directory,reply;

static long spawn(const char *path) {
    int child;
    long pid=syscall_fork(&child);
    if(pid<0) finish(60);
    if(child) {
        const char *args[]={path,NULL}, *env[]={NULL};
        syscall6(59,(long)path,(long)args,(long)env,0,0,0); // execve
        finish(61);
    }
    return pid;
}
static void reap(long pid) {
    int status=0;
    if(syscall6(7,pid,(long)&status,0,0,0,0)!=pid || (status&255)) finish(62);
    if(status) finish(status>>8);
}

// One caller at a time. Keep its pending request on the stack while the
// selected provider starts and publishes a send right via the Mach protocol.
static void activate(Service *s) {
    if(s->endpoint) return;
    long pid=spawn(s->program);
    Request registration;
    if(receive_request(directory,&registration) || registration.id!=PUBLISH ||
       !registration.right || registration.body.pid!=pid || registration.body.code ||
       registration.body.serial!=1 ||
       chars(registration.body.name)!=chars(s->name) ||
       !equal_bytes(registration.body.name,s->name,chars(s->name))) finish(63);
    s->pid=pid;
    s->endpoint=registration.right;
    s->starts++;
    if(answer(&registration,OK,0,0)) finish(64);
}

static void retire(Service *s,Dict *out) {
    Dict command;
    Envelope result;
    uint64_t calls;
    reset_dict(&command);
    if(!put_text(&command,"op","stop") || !transact(s->endpoint,reply,&command,&result) ||
       result.port || !is_bool(&result.dict,"ok",1) ||
       !get_number(&result.dict,"calls",&calls)) finish(65);
    reap(s->pid);
    if(drop_send(s->endpoint)) finish(66);
    s->pid=s->endpoint=0;
    if(!put_bool(out,"ok",1) || !put_number(out,"calls",calls)) finish(67);
}
