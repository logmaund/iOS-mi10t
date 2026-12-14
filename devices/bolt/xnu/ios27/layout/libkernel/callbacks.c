// Bootstrap services for the source-built libkernel test only.
#include "_libkernel_init.h"
#include "../os/tsd.h"
#include "init.h"
#ifdef APPLE_LIBS
#include "libs/library_api.h"
#endif
#include "../../dynprobe/xnu_wait.h"

// Apple libsyscall wrappers linked from _libc_funcptr.c.
extern void *malloc(size_t);
extern void *realloc(void *,size_t);
extern void *reallocf(void *,size_t);
extern void free(void *);
extern void *malloc_type_malloc(size_t,malloc_type_id_t);
extern void *malloc_type_realloc(void *,size_t,malloc_type_id_t);
extern void malloc_type_free(void *,malloc_type_id_t);
extern int pthread_current_stack_contains_np(const void *,size_t);
extern void _pthread_clear_qos_tsd(mach_port_t);
extern _libkernel_functions_t _libkernel_functions;

enum { page=16384, stack_bytes=5*page, capacity=4*page, tag=0x5155 };
typedef struct { size_t size,mapping; } Block;
_Static_assert(sizeof(Block)==16,"aligned payload");
typedef struct {
#ifdef APPLE_LIBS
    LabThread native;
    long *owned;
    unsigned passes,small,large;
#else
    _Alignas(16) void *slots[128];
#endif
    long id,stack,port;
    int error;
    unsigned ready,done,retire,cleared,typed,allocs,frees,failed;
    unsigned char *payload;
#ifdef LAB_SYSTEM
    bool accept_type_ids;
#endif
} Thread;
#ifdef LAB_STRINGS
#include "libs/byte_strings.h"
#ifdef LAB_SYSTEM
#include "libs/system_lab.h"
#endif
int *__error(void) { return _os_tsd_get_direct(__TSD_ERRNO); }
char *lab_error_buffer(void) { return pthread_self()->error_text; }
extern void run_byte_strings(void);
#endif
static Thread main_thread,workers[2];
static unsigned start;
static struct _libkernel_functions services;

__attribute__((noreturn)) static void fail(int code) {
#ifdef APPLE_LIBS
    say("LIBKERNEL worker failure "); say_number(code); say("\n");
#endif
    syscall6(SYS_exit,code,0,0,0,0,0);
    __builtin_unreachable();
}

static long tid(void) { return syscall6(self_id,0,0,0,0,0,0); }

static void **slots(Thread *t) {
#ifdef APPLE_LIBS
    return t->native.tsd;
#else
    return t->slots;
#endif
}

static void install(Thread *t) {
    t->id=tid();
    if(t->id<=0) fail(191);
    slots(t)[__TSD_THREAD_SELF]=t;
    slots(t)[__TSD_ERRNO]=&t->error;
#ifdef LAB_SYSTEM
    if(t==&main_thread) t->port=trap8(-27,0,0,0,0,0,0,0,0);
    if(!MACH_PORT_VALID(t->port)) fail(243);
    slots(t)[__TSD_MACH_THREAD_SELF]=(void *)(uintptr_t)t->port;
#endif
    // ARM64 _thread_set_tsd_base, as in libsyscall/custom/custom.s.
    trap8(0x80000000,(long)slots(t),0,0,2,0,0,0,0);
#ifdef APPLE_LIBS
    lab_attach(&t->native);
#endif
}

__attribute__((noinline)) static Thread *current(void) {
    void **base=_os_tsd_get_base();
    if(base!=slots(&main_thread) && base!=slots(&workers[0]) && base!=slots(&workers[1])) fail(192);
    Thread *t=_os_tsd_get_direct(__TSD_THREAD_SELF);
    if((void *)t!=(void *)base || t->id!=tid() || _os_tsd_get_direct(__TSD_ERRNO)!=&t->error)
        fail(193);
    return t;
}

#ifdef APPLE_LIBS
#include "libs/exercise.h"
#endif

// Larger requests retain the bounded anonymous mapping fallback.
static void *allocate(size_t size) {
    Thread *t=current();
#ifdef APPLE_LIBS
    void *small=mfm_alloc(size);
    if(small) {
        if(!mfm_claimed_address(small) || mfm_alloc_size(small)<size) fail(228);
        t->small++;
        t->allocs++;
        return small;
    }
#endif
    if(size<=capacity) {
        size_t n=(size+sizeof(Block)+page-1)&~(size_t)(page-1);
        long base=syscall6(197,0,n,3,0x1002,-1,0);
        if(base>0) {
            Block *b=(Block *)base;
            *b=(Block){size,n};
#ifdef APPLE_LIBS
            t->large++;
#endif
            t->allocs++;
            return b+1;
        }
    }
    *(int *)_os_tsd_get_direct(__TSD_ERRNO)=12;
    t->failed++;
    return NULL;
}

static void release(void *ptr) {
    if(!ptr) return;
#ifdef APPLE_LIBS
    if(mfm_claimed_address(ptr)) {
        mfm_free(ptr);
        current()->frees++;
        return;
    }
#endif
    Block *b=(Block *)ptr-1;
    if(syscall6(73,(long)b,b->mapping,0,0,0,0)) fail(194);
    current()->frees++;
}

static inline size_t allocation_size(void *ptr) {
#ifdef APPLE_LIBS
    if(mfm_claimed_address(ptr)) return mfm_alloc_size(ptr);
#endif
    return ((Block *)ptr-1)->size;
}

#ifdef LAB_SYSTEM
size_t malloc_size(const void *ptr) {
    return ptr?allocation_size((void *)ptr):0;
}
#endif

static void *resize(void *ptr,size_t size) {
    unsigned char *next=allocate(size);
    if(!next || !ptr) return next;
    size_t previous=allocation_size(ptr);
    for(size_t i=0;i<size && i<previous;i++) next[i]=((unsigned char *)ptr)[i];
    release(ptr);
    return next;
}

static void type_check(malloc_type_id_t type) {
#ifdef LAB_SYSTEM
    // The initial callback probe checks its exact tag. Subsequent clients
    // may supply arbitrary type IDs, which this bounded arena does not bin.
    Thread *t=current();
    if(!t->accept_type_ids && type!=tag) fail(195);
    t->typed++;
#else
    if(type!=tag) fail(195);
    current()->typed++;
#endif
}
static void *typed_alloc(size_t n,malloc_type_id_t type) {
    type_check(type);
    return allocate(n);
}
static void *typed_resize(void *p,size_t n,malloc_type_id_t type) {
    type_check(type);
    return resize(p,n);
}
static void typed_release(void *p,malloc_type_id_t type) {
    type_check(type);
    release(p);
}

// Only worker stacks have known bounds in this fixture.
static int contains(const void *addr,size_t len) {
    Thread *t=current();
    if(t==&main_thread) return -45; // ENOTSUP
    uintptr_t lo=t->stack,hi=lo+4*page,p=(uintptr_t)addr;
    if(len>UINTPTR_MAX-p) return -22;
    return p>=lo && p+len<=hi;
}

static void clear_qos(mach_port_t port) {
    Thread *t=current();
    if(!port || port!=t->port || t->cleared++) fail(196);
    _os_tsd_set_direct(__TSD_THREAD_QOS_CLASS,NULL);
}

_libkernel_functions_t startup_callbacks(void) {
    // Runtime assignments keep the interpreter independent of self-relocation.
    services.version=5;
    services.malloc=allocate;
    services.free=release;
    services.realloc=resize;
    services.malloc_type_malloc=typed_alloc;
    services.malloc_type_realloc=typed_resize;
    services.malloc_type_free=typed_release;
    services.pthread_current_stack_contains_np=contains;
    services.pthread_clear_qos_tsd=clear_qos;
    return &services;
}

__attribute__((noreturn)) static void worker(long memory,long port,long fn,Thread *t) {
    (void)fn;
    if((t!=workers && t!=workers+1) || memory!=t->stack+4*page || port<=0) fail(197);
    t->port=port;
    install(t);
    int local=0;
    if(current()!=t || pthread_current_stack_contains_np(&local,sizeof(local))!=1 ||
       pthread_current_stack_contains_np((void *)(memory-1),2)!=0 ||
       pthread_current_stack_contains_np(t,sizeof(*t))!=0 ||
       pthread_current_stack_contains_np(&local,SIZE_MAX)!=-22) fail(198);
    _os_tsd_set_direct(__TSD_THREAD_QOS_CLASS,t);
#ifdef APPLE_LIBS
    if(!key_install(t)) fail(229);
#endif
#ifdef LAB_STRINGS
    const char *error_message=strerror(t==workers?-7:-9);
    if(__error()!=&t->error || error_message!=t->native.error_text) fail(240);
    if(t==workers) strtol("?",NULL,10);
    else strtoll("999999999999999999999",NULL,10);
#endif
    publish(&t->ready,1);
    if(!await_phase(&start,1)) fail(199);
#ifdef LAB_STRINGS
    if(t->error!=(t==workers?EINVAL:ERANGE) ||
       strcmp(error_message,t==workers?"Unknown error: -7":"Unknown error: -9")) fail(241);
    t->error=0;
#endif
#ifdef LAB_SYSTEM
    system_worker(t==workers?0:1);
#endif

#ifdef APPLE_LIBS
    if(!keys_live(t) || !mfm_claimed_address(t->payload)) fail(230);
#endif
    // The main thread owns the original allocation until it signals start.
    unsigned char *p=malloc_type_realloc(t->payload,page+19,tag);
    unsigned char mark=t==workers ? 17 : 41;
    if(!p || ((uintptr_t)p&15) || current()!=t || t->error) fail(200);
    for(unsigned i=0;i<37;i++) if(p[i]!=mark+i) fail(201);
#ifdef APPLE_LIBS
    if(mfm_claimed_address(p)) fail(231);
#endif
    p[page+18]=mark;
    if(realloc(p,SIZE_MAX) || t->error!=12 || p[page+18]!=mark) fail(202);
    p=realloc(p,17);
    if(!p) fail(203);
    for(unsigned i=0;i<17;i++) if(p[i]!=mark+i) fail(204);
    t->payload=p;
    unsigned char *q=malloc_type_malloc(31,tag);
    if(!q || reallocf(q,capacity+1) || t->failed!=2) fail(205);
    if(_os_tsd_get_direct(__TSD_THREAD_QOS_CLASS)!=t) fail(206);
    _pthread_clear_qos_tsd(port);
    if(_os_tsd_get_direct(__TSD_THREAD_QOS_CLASS) || t->cleared!=1 ||
       t->typed!=2 || t->allocs!=3 || t->frees!=3) fail(207);
#ifdef APPLE_LIBS
    if(!mfm_claimed_address(t->payload) || t->small!=2 || t->large!=1 || !drain(t)) fail(232);
    lab_detach(&t->native);
#endif
    publish(&t->done,1);
    // No stack can disappear while the other worker can still allocate.
    if(!await_phase(&t->retire,1)) fail(219);
    syscall6(terminate_call,t->stack,stack_bytes,port,0,0,0);
    fail(208);
}

#ifdef APPLE_THREADS
void lab_start(LabThread *,long,void *) __attribute__((noreturn));
void run_threads(void);
static void entry(long memory,long port,long fn,void *arg) {
    if(arg==workers || arg==workers+1) worker(memory,port,fn,arg);
    lab_start((LabThread *)memory,port,arg);
}
#else
#define entry worker
#endif

static int gone(Thread *t) {
    for(int i=0;i<5;i++) {
        for(int attempt=0;;attempt++) {
            long rc=syscall6(74,t->stack+i*page,page,3,0,0,0);
            if(rc==-12) break;
            if(rc || attempt==200) return 0;
            syscall6(wait_call,compare_wait,(long)&t->done,1,1000,0,0);
        }
    }
    return 1;
}

int callbacks_intact(void) {
    Thread *t=current();
#ifdef LAB_INSTANCES
    // The first check precedes the proxy lab. The final check must include
    // its exact number of typed allocations and matching frees.
    extern unsigned lab_instance_expected(void);
    unsigned extra=lab_instance_expected();
#ifdef LAB_IVARS
    extern unsigned lab_ivar_expected(void);
    extra+=lab_ivar_expected();
#ifdef LAB_PROPERTIES
    extern unsigned lab_property_expected(void);
    extra+=lab_property_expected();
#ifdef LAB_SB_ENTRY
    extern unsigned lab_entry_expected(void);
    extra+=lab_entry_expected();
#endif
#endif
#endif
    const unsigned expected=14+extra,typed=10+extra;
#elif defined(LAB_OBJC_RUNTIME)
    const unsigned expected=14,typed=10;
#elif defined(LAB_SYSTEM)
    const unsigned expected=10,typed=6;
#elif defined(LAB_STRINGS)
    const unsigned expected=5; // Includes two duplicate strings.
#else
    const unsigned expected=3;
#endif
#ifdef APPLE_LIBS
#ifdef LAB_SYSTEM
    if(t->small!=expected-1 || t->large!=1 || t->failed!=1 || t->typed!=typed) return 0;
#ifdef LAB_OBJC_RUNTIME
    if(t->native.pools.depth || t->native.pools.used) return 0;
#endif
#else
    if(t->small!=expected || t->large) return 0;
#endif
    if(t->passes || !arena_last_value(t->owned) || !keys_live(t))
        return 0;
#endif
    return t==&main_thread && _libkernel_functions==&services && t->error==57 &&
#ifndef LAB_SYSTEM
        !t->failed && t->typed==2 &&
#endif
        t->allocs==expected && t->frees==expected;
}

int run_callbacks(void) {
    if(_libkernel_functions!=&services) return 209;
#ifdef APPLE_LIBS
    lab_list_init();
#endif
    install(&main_thread);
#ifdef APPLE_LIBS
    if(!arena_start()) return 233;
    if(!key_setup() || !key_install(&main_thread)) return 234;
#endif
    main_thread.error=57;
    if(current()!=&main_thread || syscall6(register_call,(long)entry,0,0,0,0,0)<0) return 210;
    void *zero=malloc(0);
    if(!zero || (uintptr_t)zero%16) return 211;
    free(zero);
    for(unsigned i=0;i<2;i++) {
        Thread *t=&workers[i];
        t->payload=malloc(37);
        if(!t->payload) return 211;
        for(unsigned j=0;j<37;j++) t->payload[j]=(i?41:17)+j;
        t->stack=syscall6(197,0,stack_bytes,3,0x1002,-1,0);
        if(t->stack<=0) return 212;
        long top=t->stack+4*page;
        if(syscall6(create_call,(long)worker,(long)t,top,top,custom_stack,0)<0 ||
           !await_phase(&t->ready,1)) return 213;
    }
    if(workers[0].id==workers[1].id || workers[0].port==workers[1].port ||
       workers[0].id==main_thread.id || workers[1].id==main_thread.id) return 214;
#ifdef APPLE_LIBS
    // All three threads have stored non-null values and both workers are parked.
    if(pthread_key_delete(temporary) || pthread_key_create(&recycled,NULL) ||
       recycled!=temporary || !keys_live(&main_thread)) return 235;
#endif
#ifdef LAB_SYSTEM
    system_begin();
#endif
    publish(&start,1);
#ifdef LAB_SYSTEM
    system_release();
#endif
    // Finish all guest allocations before checking either former stack range.
    if(!await_phase(&workers[0].done,1) || !await_phase(&workers[1].done,1)) return 220;
    for(unsigned i=0;i<2;i++) publish(&workers[i].retire,1);
    for(unsigned i=0;i<2;i++) {
        Thread *t=&workers[i];
        if(!gone(t)) return 221+i;
        if(t->error!=12 || !t->payload || t->payload[16]!=(i?41:17)+16) return 216;
        malloc_type_free(t->payload,tag);
        t->payload=NULL;
    }
#ifdef APPLE_THREADS
    run_threads();
#ifdef APPLE_SYNC
    extern void run_sync(void);
    run_sync();
#endif
#endif
#ifdef LAB_STRINGS
    if(main_thread.allocs!=3 || main_thread.frees!=3 || main_thread.error!=57) fail(242);
    run_byte_strings();
#ifdef LAB_SYSTEM
    if(main_thread.small!=5 || main_thread.large || main_thread.frees!=5 ||
       main_thread.allocs!=5 || main_thread.typed!=2 || main_thread.failed) fail(244);
    main_thread.accept_type_ids=true;
    run_system_lab();
#ifdef LAB_OBJC_RUNTIME
    if(main_thread.allocs!=10 || main_thread.frees!=10 || main_thread.typed!=6) fail(248);
    extern void run_objc_lab(void);
    run_objc_lab();
#ifdef LAB_TAGGED
    extern void run_tagged(void);
    run_tagged();
#endif
#endif
#endif
#endif
    return callbacks_intact() ? 0 : 217;
}

#ifdef APPLE_LIBS
// The main thread keeps its key through constructors, suspension and the client.
int finish_libraries(void) {
#ifdef LAB_SYSTEM
    if((uintptr_t)slots(&main_thread)[__TSD_MACH_THREAD_SELF]!=main_thread.port) return 0;
#endif
    int clean=drain(&main_thread) && !pthread_key_delete(stable) &&
              !pthread_key_delete(recycled) && arena_empty();
#ifdef LAB_SYSTEM
    slots(&main_thread)[__TSD_MACH_THREAD_SELF]=NULL;
    if(trap8(-18,mach_task_self(),main_thread.port,0,0,0,0,0,0)) return 0;
#endif
    return clean;
}
#endif
