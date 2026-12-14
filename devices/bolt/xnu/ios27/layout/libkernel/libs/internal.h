// Private dependencies of the two selected Apple translation units.
#include "init.h"
#include <limits.h>
#include <stdbool.h>
#include <sys/param.h>
#include <ptrauth.h>
#include "library_api.h"

typedef unsigned LabLock;
static inline void lab_lock(LabLock *lock) {
    while(__atomic_exchange_n(lock,1,__ATOMIC_ACQUIRE))
        syscall6(515,1,(long)lock,1,5000,0,0);
}
static inline void lab_unlock(LabLock *lock) {
    __atomic_store_n(lock,0,__ATOMIC_RELEASE);
    syscall6(516,1,(long)lock,0,0,0,0);
}

#ifdef LAB_MALLOC
#define CONFIG_EARLY_MALLOC 1
#define MFM_TESTING 1
#include "early_malloc.h"
#define static_assert _Static_assert
#define _MALLOC_LOCK_INIT 0
typedef LabLock _malloc_lock_s;
#define _malloc_lock_lock lab_lock
#define _malloc_lock_unlock lab_unlock
#define os_atomic_load(p,order) __atomic_load_n((p),__ATOMIC_ACQUIRE)
#define os_atomic_store(p,v,order) __atomic_store_n((p),(v),__ATOMIC_RELEASE)
#define _os_set_crash_log_cause_and_message(code,msg) ((void)0)
#ifndef __probable
#define __probable(v) __builtin_expect(!!(v),1)
#endif
#define DISABLE_ASLR 1
#define MALLOC_ADD_GUARD_PAGE_FLAGS 2
#define mvm_plat_map(map) 0

// The project's VM adapter reserves a guard page at either end. Only
// mfm_initialize's own fresh anonymous reservation can become read/write.
static void *reservation;
static size_t reserved_size;
static void *mvm_allocate_pages_plat(size_t n,int alignment,int flags,int tag,int map) {
    if(reservation || n!=4*1024*1024 || alignment || !(flags&MALLOC_ADD_GUARD_PAGE_FLAGS) ||
       tag!=VM_MEMORY_MALLOC || map) return NULL;
    long p=syscall6(197,0,n+32768,0,0x1002,-1,0);
    if(p<=0) return NULL;
    reserved_size=n;
    return reservation=(void *)(p+16384);
}
static int lab_commit(mach_port_t task,mach_vm_address_t *address,mach_vm_size_t n,
                      int mask,int flags,int object,int offset,bool copy,
                      int prot,int max_prot,int inherit) {
    if(!reservation || task!=mach_task_self() || *address!=(uintptr_t)reservation ||
       n!=reserved_size || mask || !(flags&VM_FLAGS_OVERWRITE) || object || offset || copy ||
       prot!=VM_PROT_DEFAULT || max_prot!=VM_PROT_ALL || inherit!=VM_INHERIT_DEFAULT) return 1;
    return syscall6(74,*address,n,3,0,0,0);
}
#define mach_vm_map lab_commit
#else
#define PTHREAD_KEY_LEGACY_SUPPORT 0
#ifndef PTHREAD_DESTRUCTOR_ITERATIONS
#define PTHREAD_DESTRUCTOR_ITERATIONS 4
#endif
#define VARIANT_DYLD 0
#define _INTERNAL_POSIX_THREAD_KEYS_MAX 256
#define _INTERNAL_POSIX_THREAD_KEYS_END 512
#define _PTHREAD_LOCK_INITIALIZER 0
typedef LabLock _pthread_lock;
#define _pthread_lock_lock lab_lock
#define _pthread_lock_unlock lab_unlock
#define pthread_t LabThread *
#define _pthread_getspecific_direct _os_tsd_get_direct
#define _pthread_setspecific_direct _os_tsd_set_direct
#define _pthread_self_direct() ((LabThread *)_os_tsd_get_direct(__TSD_THREAD_SELF))
#define os_unlikely(x) __builtin_expect(!!(x),0)
#define PTHREAD_CLIENT_CRASH(code,msg) __builtin_trap()
enum { PTHREAD_INTROSPECTION_THREAD_CREATE=2, PTHREAD_INTROSPECTION_THREAD_DESTROY=3 };
static _pthread_lock _pthread_list_lock;
static TAILQ_HEAD(ThreadList,LabThread) __pthread_head;
static inline void _pthread_validate_signature(LabThread *t) {
    if(!t || t->tsd[__TSD_THREAD_SELF]!=t || t->signature!=(uintptr_t)t)
        __builtin_trap();
}
void lab_list_init(void) { TAILQ_INIT(&__pthread_head); }
void lab_attach(LabThread *t) {
    t->signature=(uintptr_t)t;
    lab_lock(&_pthread_list_lock);
    TAILQ_INSERT_TAIL(&__pthread_head,t,tl_plist);
    lab_unlock(&_pthread_list_lock);
}
void lab_detach(LabThread *t) {
    lab_lock(&_pthread_list_lock);
    TAILQ_REMOVE(&__pthread_head,t,tl_plist);
    lab_unlock(&_pthread_list_lock);
}
#endif
