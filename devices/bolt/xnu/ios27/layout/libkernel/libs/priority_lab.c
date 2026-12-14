// BaseBoard priority test. All policy operations target the calling guest thread.
#include "../../../mach/ports.h"
#include "../os/tsd.h"
#include <errno.h>
#include "byte_strings.h"

extern void BSSetMainThreadPriorityFixedForUI(int);
extern int proc_setthread_cpupercent(unsigned,unsigned);
extern int lab_on_initial_thread(void);
#define VERIFY(c) do { if(!(c)) { say("LIBKERNEL priority failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)

// Local diagnostic identities. Do not pass project objects to system logging.
char lab_ui_name,lab_ui_header,lab_ui_worker,lab_ui_fixed,lab_ui_share,lab_ui_cpu;
void *lab_ui_logger;
uint64_t lab_ui_pair=0x08200202,lab_ui_single=0x08200102;
static struct {
    unsigned checked,fixed,share,limits,enabled,errors,bad;
    const void *inject,*diagnostic;
} attempt;
static unsigned worker_seen,cycles,fixed_calls,cpu_calls,restores,failures,invalid;

// thread_policy_get(THREAD_EXTENDED_POLICY), one integer and get_default=false.
// Read the policy back from XNU rather than inferring it from a setter result.
static int policy(void) {
    typedef struct { Header h; uint8_t ndr[8]; uint32_t flavor,count,defaults; } RequestUI;
    typedef struct { Header h; uint8_t ndr[8]; uint32_t rc,count,share,defaults; } ReplyUI;
    _Static_assert(sizeof(RequestUI)==44 && sizeof(ReplyUI)==48,"thread_policy_get");
    Port thread=(uintptr_t)_os_tsd_get_direct(__TSD_MACH_THREAD_SELF);
    if(!thread || thread==UINT32_MAX) return -1;
    Port reply=reply_port();
    if(!reply) return -1;
    union { Buffer b; RequestUI request; ReplyUI result; } u;
    u.request=(RequestUI){.h={COPY_SEND|(MAKE_ONCE<<8),sizeof(RequestUI),thread,reply,0,3618},
                          .ndr={[4]=1},.flavor=1,.count=1};
    unsigned rc=message(&u.b,SEND|KOBJECT_CALL,reply);
    if(drop_receive(reply) || rc || u.b.h.id!=3718 || u.b.h.local!=reply || u.b.h.remote ||
       (u.b.h.bits&COMPLEX) || u.b.h.size!=sizeof(ReplyUI) || u.result.rc ||
       u.result.count!=1 || u.result.defaults || u.result.share>1) return -1;
    return u.result.share;
}

int lab_ui_main(void) {
    attempt.checked++;
    return lab_on_initial_thread();
}
int lab_ui_properties(unsigned flags,uintptr_t priority,unsigned voucher) {
    if(!lab_on_initial_thread() || attempt.checked!=1 || priority || voucher ||
       (flags!=4 && flags!=8) || attempt.fixed || attempt.share || attempt.limits) {
        attempt.bad++;
        return EINVAL;
    }
    if(flags==4) attempt.fixed++;
    else attempt.share++;
    if(attempt.inject==(flags==4?&lab_ui_fixed:&lab_ui_share)) return EINVAL;
    // bsdthread_ctl(BSDTHREAD_CTL_SET_SELF, 0, 0, flags).
    long rc=syscall6(478,0x100,0,0,flags,0,0);
    if(rc) { attempt.bad++; say("LIBKERNEL priority set errno "); say_number(-rc); say("\n"); }
    return -rc;
}
int lab_ui_invalid(void) {
    invalid++;
    *__error()=EINVAL;
    return -1;
}
int lab_ui_limit(int pid,unsigned flavor,uintptr_t packed) {
    if(!lab_on_initial_thread() || attempt.fixed!=1 || attempt.limits++ ||
       pid!=-1 || flavor!=3 || packed!=(90u|(30u<<8))) {
        attempt.bad++;
        return -1;
    }
    // proc_rlimit_control(-1, RLIMIT_THREAD_CPULIMITS, packed).
    if(attempt.inject==&lab_ui_cpu) { *__error()=EINVAL; return -1; }
    long rc=syscall6(446,pid,flavor,packed,0,0,0);
    if(rc) { attempt.bad++; *__error()=-rc; say("LIBKERNEL priority limit errno "); say_number(-rc); say("\n"); }
    return rc?-1:0;
}
int lab_ui_enabled(void *logger,unsigned kind) {
    if(logger!=lab_ui_logger || kind!=16) attempt.bad++;
    attempt.enabled++;
    return 1;
}
void lab_ui_log(void *header,void *logger,unsigned kind,const void *tag,const uint8_t *buf,unsigned len) {
    attempt.errors++;
    attempt.diagnostic=tag;
    int cpu=tag==&lab_ui_cpu;
    if(header!=&lab_ui_header || logger!=lab_ui_logger || kind!=16 || len!=(cpu?18:12)) {
        attempt.bad++;
        return;
    }
    uint32_t prefix;
    void *name;
    memcpy(&prefix,buf,4);
    memcpy(&name,buf+4,8);
    if(name!=&lab_ui_name || prefix!=(cpu?lab_ui_pair:lab_ui_single)) attempt.bad++;
    if(cpu) {
        int error;
        memcpy(&error,buf+14,4);
        if(buf[12] || buf[13]!=4 || error!=EINVAL) attempt.bad++;
    }
}

static void begin(const void *inject) {
    lab_ui_logger=&lab_ui_logger;
    attempt=(__typeof__(attempt)){.inject=inject};
}
static int observed(unsigned fixed,unsigned share,const void *diagnostic) {
    return !attempt.bad && attempt.checked==1 && attempt.fixed==fixed && attempt.share==share &&
           attempt.limits==fixed && attempt.enabled==!!diagnostic && attempt.errors==!!diagnostic &&
           attempt.diagnostic==diagnostic;
}
// One lifecycle worker runs this before publishing readiness. Main waits for
// both joins before taking ownership of the instrumentation.
int lab_priority_worker(void) {
    VERIFY(!lab_on_initial_thread() && policy()==1);
    begin(NULL);
    BSSetMainThreadPriorityFixedForUI(1);
    VERIFY(observed(0,0,&lab_ui_worker) && policy()==1);
    worker_seen++;
    return 1;
}
int lab_priority_start(void) {
    VERIFY(worker_seen==1 && lab_on_initial_thread() && policy()==1);
    int saved=*__error();
    begin(NULL);
    VERIFY(proc_setthread_cpupercent(100,30)==-1 && *__error()==EINVAL);
    *__error()=0;
    VERIFY(proc_setthread_cpupercent(90,1u<<24)==-1 && *__error()==EINVAL);
    VERIFY(invalid==2 && !attempt.bad && !attempt.limits);
    // The original code continues to CPU limiting after a fixed-policy error.
    begin(&lab_ui_fixed);
    BSSetMainThreadPriorityFixedForUI(1);
    VERIFY(observed(1,0,&lab_ui_fixed) && policy()==1);
    failures++;
    begin(&lab_ui_cpu);
    BSSetMainThreadPriorityFixedForUI(1);
    VERIFY(observed(1,0,&lab_ui_cpu) && policy()==0);
    failures++;
    begin(&lab_ui_share);
    BSSetMainThreadPriorityFixedForUI(0);
    VERIFY(observed(0,1,&lab_ui_share) && policy()==0);
    failures++;
    begin(NULL);
    BSSetMainThreadPriorityFixedForUI(0);
    VERIFY(observed(0,1,NULL) && policy()==1);
    *__error()=saved;
    begin(NULL);
    return 1;
}
int lab_priority_checkpoint(unsigned pass) {
    VERIFY(pass==cycles && observed(1,0,NULL) && policy()==0);
    fixed_calls+=attempt.fixed;
    cpu_calls+=attempt.limits;
    begin(NULL);
    BSSetMainThreadPriorityFixedForUI(0);
    VERIFY(observed(0,1,NULL) && policy()==1);
    restores+=attempt.share;
    cycles++;
    begin(NULL);
    return 1;
}
void lab_priority_report(void) {
    say("LIBKERNEL SB priority "); say_number(fixed_calls); say(" fixed, ");
    say_number(cpu_calls); say(" CPU limits 90 percent 30 ms, "); say_number(restores); say(" restored\n");
    say("LIBKERNEL SB priority XNU timeshare 1 fixed 0 restored 1, "); say_number(cycles); say(" cycles\n");
    say("LIBKERNEL SB priority worker refused, "); say_number(failures); say(" error paths, ");
    say_number(invalid); say(" invalid CPU arguments rejected\n");
}
