// Included by the service build of the Objective-C application.
#include "protocol.h"

static int receive_job(Request *job) {
    if(syscall6(SYS_read,INPUT,(long)job,sizeof(*job),0,0,0)!=sizeof(*job)) return 151;
    if(job->attempt<job->failures) {
        REPORT("temporary failure requested");
        return TEMPORARY;
    }
    if(job->operation!=PROBE || job->argument>1000) {
        REPORT("request rejected");
        return INVALID;
    }
    return 0;
}

static int serve(Request job) {
    uint32_t pid=syscall6(SYS_getpid,0,0,0,0,0,0);
    for(unsigned i=0;i<2;i++) {
        if(i) {
            int error=receive_job(&job);
            if(error) return error;
        }
        Reply reply={pid,job.sequence,[BoltChild probe:(int)job.argument]};
        if(syscall6(SYS_write,OUTPUT,(long)&reply,sizeof(reply),0,0,0)!=sizeof(reply)) return 152;
    }
    char extra;
    if(syscall6(SYS_read,INPUT,(long)&extra,1,0,0,0)!=0) return 153;
    return REPORT("two jobs complete") ? 0 : 154;
}
