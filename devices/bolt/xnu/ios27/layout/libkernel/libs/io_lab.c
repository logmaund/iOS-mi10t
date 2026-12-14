// Guest-only I/O policy. The kernel decides whether the client may opt in.
#include "init.h"
#include <errno.h>
#include "byte_strings.h"
#define VERIFY(e) do { if(!(e)) { say("LIBKERNEL IO failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern int getiopolicy_np(int,int);
extern int setiopolicy_np(int,int,int);
extern int lab_drain_launch(unsigned);
extern void lab_launch_report(void);
extern unsigned lab_submitted;
extern const uint32_t lab_image_header[];
const char lab_io_format[]="Error setting low space io policy: %d (%s)";
uint64_t lab_io_pair=0x04000202;
static char logger;
static int saved,initial_mode,policy_error,restoring;
static unsigned requests,denied,logs,unchanged,errors,common,claims,enabled,drops,reads;

typedef struct { int scope,type,policy; } Policy;
_Static_assert(sizeof(Policy)==12,"iopolicysys record");
int lab_iopolicysys(int command,Policy *p) {
    if(!p || p->type!=9 || p->scope || (command!=1 && command!=2)) {
        errors++;
        *__error()=EINVAL;
        return -1;
    }
    if(command==2 && !restoring) {
        if(p->policy!=1 || lab_submitted!=(requests>=2)) errors++;
        requests++;
    } else if(command==1) {
        reads++;
    } else if(p->policy!=initial_mode) {
        errors++;
        return -1;
    }
    long result=syscall6(322,command,(long)p,0,0,0,0);
    if(command==2 && !restoring) policy_error=result<0?-result:0;
    if(result<0) { *__error()=-result; return -1; }
    return 0;
}

void *lab_io_common(void) {
    if(!policy_error || *__error()!=policy_error) errors++;
    common++;
    return &logger;
}
void *lab_io_claim(void *obj) {
    if(obj!=&logger || ++claims!=common) errors++;
    return obj;
}
int lab_io_enabled(void *obj,unsigned kind) {
    if(obj!=&logger || kind!=16 || ++enabled!=claims) errors++;
    return 1;
}
void lab_io_log(const uint32_t *header,void *obj,unsigned kind,const char *format,
                const unsigned char *data,unsigned count) {
    if(header!=lab_image_header || obj!=&logger || kind!=16 || format!=lab_io_format ||
       !data || count!=18) { errors++; return; }
    uint32_t prefix;
    int code;
    const char *message;
    memcpy(&prefix,data,4);
    memcpy(&code,data+4,4);
    memcpy(&message,data+10,8);
    if(prefix!=lab_io_pair || code!=policy_error || data[8]!=0x20 || data[9]!=8 ||
       !message || message!=strerror(code) || !*message || ++logs!=enabled) errors++;
}
void lab_io_drop(void *obj) {
    if(obj!=&logger || ++drops!=logs) errors++;
}

int lab_io_begin(unsigned pass) {
    VERIFY(requests==pass && !lab_submitted && !errors && !restoring);
    saved=*__error();
    initial_mode=getiopolicy_np(9,0);
    VERIFY(initial_mode==0 || initial_mode==1);
    policy_error=-1;
    return 1;
}
int lab_io_result(unsigned pass,unsigned multi) {
    VERIFY(lab_submitted==multi && lab_drain_launch(pass));
    VERIFY(requests==pass+1 && !errors && policy_error>=0);
    int after=getiopolicy_np(9,0);
    if(policy_error) {
        VERIFY(policy_error==EPERM && after==initial_mode);
        denied++;
    } else {
        VERIFY(after==1);
        if(after!=initial_mode) {
            restoring=1;
            int rc=setiopolicy_np(9,0,initial_mode);
            restoring=0;
            VERIFY(!rc);
        }
    }
    VERIFY(logs==denied && drops==denied && !errors);
    VERIFY(getiopolicy_np(9,0)==initial_mode && reads==requests*3);
    unchanged++;
    *__error()=saved;
    return 1;
}
void lab_io_report(void) {
    say("LIBKERNEL SB IO "); say_number(requests); say(" low-space requests, ");
    say_number(denied); say(" denied, "); say_number(logs); say(" error logs, ");
    say_number(unchanged); say(" unchanged\n");
    lab_launch_report();
}
