// Test-only surroundings for Apple's source-built libkernel startup code.
// No pointers into the cache. No dlsym clients in this experiment.
#include "_libkernel_init.h"
#include "init.h"
#include "../../mach/ports.h"

extern _libkernel_functions_t _libkernel_functions;
extern int mach_init(void);
extern int _mach_fork_child(void);
extern mach_port_t mach_task_self_;
extern int vm_kernel_page_shift,vm_page_shift;
extern vm_size_t vm_kernel_page_size,vm_kernel_page_mask,vm_page_size,vm_page_mask;

// Storage normally supplied by mig_reply_port.c and x18.c.
mach_port_t _task_reply_port;
void (*update_tpidr)(uint64_t);
static unsigned task_count,reply_count,self_count;
#ifdef APPLE_CALLBACKS
extern _libkernel_functions_t startup_callbacks(void);
#else
static const struct _libkernel_functions minimal={.version=1};
#endif
static _libkernel_functions_t installed;
static mach_port_t original_task,original_reply;

mach_port_t task_self_trap(void) {
    task_count++;
    return self_task();
}
mach_port_t mach_reply_port(void) {
    reply_count++;
    return reply_port();
}
#ifndef APPLE_CALLBACKS
// Apple's _libc_funcptr.c hook is empty. Count the null call for the test.
void _pthread_set_self(void *ptr) {
    self_count+=ptr ? 100 : 1;
}

#endif

// Ask this task about one of its own rights using the initialized reply port.
static int query(mach_port_t name,unsigned right) {
    union {
        Buffer b;
        struct { Header h; Scalar result; uint32_t type; } reply;
    } w;
    _Static_assert(sizeof(w.reply)==sizeof(__Reply__mach_port_type_t),"mach_port_type reply");
    w.b.get=(GetRequest){{COPY_SEND|(MAKE_ONCE<<8),sizeof(GetRequest),
                         mach_task_self_,_task_reply_port,0,3201},{{0,0,0,0,1,0,0,0},name}};
    if(message(&w.b,SEND|KOBJECT_CALL,_task_reply_port)) return 0;
    return w.b.h.id==3301 && w.b.h.size==sizeof(w.reply) && !(w.b.h.bits&COMPLEX)
        && w.b.h.local==_task_reply_port && !w.b.h.remote && !w.reply.result.value
        && (w.reply.type&right)==right;
}

static int live(unsigned times) {
    vm_size_t page=0;
    return _libkernel_functions==installed && !update_tpidr &&
        task_count==times && reply_count==times &&
#ifndef APPLE_CALLBACKS
        self_count==times &&
#endif
        mach_task_self_ && mach_task_self_==self_task() && _task_reply_port &&
        _task_reply_port!=mach_task_self_ &&
        vm_page_shift==14 && vm_kernel_page_shift==14 &&
        vm_page_size==16384 && vm_kernel_page_size==16384 &&
        vm_page_mask==16383 && vm_kernel_page_mask==16383 &&
        host_page_size(MACH_PORT_NULL,&page)==KERN_SUCCESS && page==16384 &&
        query(mach_task_self_,MACH_PORT_TYPE_SEND) &&
        query(_task_reply_port,MACH_PORT_TYPE_RECEIVE);
}

int apple_begin(void) {
    if(_libkernel_functions || mach_task_self_ || _task_reply_port || vm_page_size ||
       vm_kernel_page_size || task_count || reply_count || self_count) return 181;
    const char *empty[]={NULL};
#ifdef APPLE_CALLBACKS
    installed=startup_callbacks();
#else
    installed=&minimal;
#endif
    __libkernel_init(installed,empty,empty,NULL);
    if(!live(1)) return 182;
    original_task=mach_task_self_;
    original_reply=_task_reply_port;
    if(mach_init() || !live(1) || original_reply!=_task_reply_port) return 183;
    struct _libkernel_late_init_config config={.version=3};
    __libkernel_init_late(&config);
    if(!live(1)) return 184;
    return 0;
}

int apple_fork_check(void) {
    int child;
    long pid=syscall_fork(&child);
    if(pid<0) return 185;
    if(child) {
        int ok=!_mach_fork_child() && live(2) && !mach_init() && live(2);
        syscall6(SYS_exit,ok?0:186,0,0,0,0,0);
        __builtin_unreachable();
    }
    int status=0;
    return syscall6(7,pid,(long)&status,0,0,0,0)!=pid || status || !live(1) ? 187 : 0;
}

int apple_intact(void) {
    return mach_task_self_==original_task && _task_reply_port==original_reply && live(1);
}
