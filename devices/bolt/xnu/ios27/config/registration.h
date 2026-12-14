// This test directory is private to the project worker and clients. Names
// come from the parsed project job. The program to exec is always fixed.
#pragma once
typedef struct { Node *name; Port right; } Entry;
static Entry entries[2];
static Port directory;

static long spawn_peer(unsigned args) {
    int child;
    long pid=syscall_fork(&child);
    if(pid<0) finish(60);
    if(child) {
        const char *argv[]={"/bin/peer",args?"client":NULL,args>1?"empty":NULL,NULL};
        const char *env[]={NULL};
        syscall6(59,(long)argv[0],(long)argv,(long)env,0,0,0);
        finish(61);
    }
    return pid;
}
static void reap(long pid) {
    int status=0;
    if(syscall6(7,pid,(long)&status,0,0,0,0)!=pid || status) finish(62);
}
static Entry *entry(Body body) {
    for(unsigned i=0;i<2;i++)
        if(entries[i].name && equals(entries[i].name,body.name)) return &entries[i];
    return NULL;
}
static void client(long owner) {
    long pid=spawn_peer(owner?1:2);
    for(unsigned i=0;i<3;i++) {
        Request r;
        if(receive_request(directory,&r) || r.id!=LOOKUP || r.right || r.body.pid!=pid)
            finish(63);
        Entry *e=entry(r.body);
        Port right=e?e->right:0;
        if(answer(&r,right?OK:MISSING,right?owner:0,right)) finish(64);
    }
    reap(pid);
}

static long activate(ServiceConfig *j,const Context *facts) {
    if(decide(j,facts)!=START) return 0;
    if(!equals(j->label,"org.darwin.dual") || !equals(j->program,"/bin/peer") ||
       !j->services) finish(65);
    unsigned count=0;
    for(Node *k=j->services+1;k<j->services->end;k=(k+1)->end) {
        if((k+1)->type!='b' || k->value>=sizeof(((Body *)0)->name)) finish(66);
        if(!(k+1)->value) continue;
        if(count==2) finish(67);
        entries[count++].name=k;
    }
    if(count!=2) finish(68);
    long pid=spawn_peer(0);
    for(unsigned i=0;i<4;i++) {
        Request r;
        if(receive_request(directory,&r) || r.id!=PUBLISH || !r.right || r.body.pid!=pid)
            finish(69);
        Entry *e=entry(r.body);
        unsigned status=!e?MISSING:e->right?EXISTS:OK;
        if(status==OK) e->right=r.right;
        else if(drop_send(r.right)) finish(70);
        if(answer(&r,status,0,0)) finish(71);
    }
    if(!entries[0].right || !entries[1].right || entries[0].right==entries[1].right) finish(72);
    return pid;
}
static void registry_test(ServiceConfig *j) {
    directory=allocate_port();
    Port reply=reply_port();
    if(!directory || !reply || bootstrap(reply,&directory,1)) finish(73);
    Context c={unknown,unknown,COLD,0};
    if(activate(j,&c)) finish(74);
    c.flag=no;
    if(activate(j,&c)) finish(75);
    client(0);
    LOG("unresolved and disabled job stayed unpublished");
    c.flag=demo;
    long pid=activate(j,&c);
    if(!pid) finish(76);
    client(pid);
    LOG("two Mach endpoints replied 11 and 12, duplicate and disabled names refused");
    reap(pid);
    for(unsigned i=0;i<2;i++) {
        if(drop_send(entries[i].right)) finish(77);
        entries[i].right=0;
        entries[i].name=0;
    }
    client(0);
    LOG("both names gone after worker exit");
}
