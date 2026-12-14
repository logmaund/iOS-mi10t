// The supervisor owns a private directory. Each client gets one initial
// provider and replacements, each started on lookup and reaped here.
#ifdef LAB_ENDPOINTS
enum { provider_count=4 };
#else
enum { provider_count=2 };
#endif
#include "../mach/protocol.h"
static Port directory;

static void open_directory(void) {
    Port reply=reply_port();
    directory=allocate_port();
    if(!directory || !reply || bootstrap(reply,&directory,1) || drop_receive(reply)) finish(120);
}

static void serve_lookups(uint32_t client) {
    const char expected[24]=SCALE_NAME;
    uint32_t previous=0;
    for(unsigned generation=1;generation<=provider_count;generation++) {
        Request lookup,publish;
        if(receive_request(directory,&lookup) || lookup.id!=LOOKUP || lookup.right ||
           lookup.body.pid!=client || !same_name(lookup.body.name,expected) ||
           lookup.body.serial!=generation || lookup.body.code || lookup.body.value) finish(121);
        int child;
        long pid=syscall_fork(&child);
        if(pid<0) finish(122);
        if(child) {
            const char *args[]={"/bin/rpc_scale",NULL,NULL,NULL},*env[]={NULL};
            if(generation==1) args[1]="delay";
#ifdef LAB_ENDPOINTS
            if(generation>=3) {
                args[1]="connection";
                args[2]=generation==3?"interrupt":"replacement";
            }
#endif
            syscall6(EXECVE,(long)args[0],(long)args,(long)env,0,0,0);
            finish(123);
        }
        if(!pid || pid==previous || receive_request(directory,&publish) ||
           publish.id!=PUBLISH || !publish.right || publish.body.pid!=pid ||
           !same_name(publish.body.name,expected) || publish.body.serial!=1 ||
           publish.body.code || publish.body.value) finish(124);
        if(answer(&publish,OK,0,0) || answer(&lookup,OK,pid,publish.right) ||
           drop_send(publish.right)) finish(125);
        // A send-once notification alone cannot establish process death.
        // Confirm a clean exit before accepting another lookup.
        int status;
        if(syscall6(WAIT4,pid,(long)&status,0,0,0,0)!=pid || status) finish(126);
        previous=pid;
    }
}
