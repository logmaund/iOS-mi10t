// Guest adapters. All descriptors and waits belong to the current XNU process.
#include "init.h"
#undef O_WRONLY
#include <sys/ulock.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/fcntl.h>
#include <stdarg.h>
#include "../os/tsd.h"
#include <errno.h>
#include "byte_strings.h"
#include "system_lab.h"

static uint32_t owner_id(void) {
    uint32_t name=(uintptr_t)_os_tsd_get_direct(__TSD_MACH_THREAD_SELF);
    if(!MACH_PORT_VALID(name) || (name&3)!=3) __builtin_trap();
    return name;
}
static bool owned(LabUnfair *lock) {
    return (__atomic_load_n(&lock->owner,__ATOMIC_RELAXED)|1u)==owner_id();
}
void os_unfair_lock_assert_owner(LabUnfair *lock) {
    if(!owned(lock)) __builtin_trap();
}
void os_unfair_lock_assert_not_owner(LabUnfair *lock) {
    if(owned(lock)) __builtin_trap();
}
bool os_unfair_lock_trylock(LabUnfair *lock) {
    uint32_t empty=0;
    return __atomic_compare_exchange_n(&lock->owner,&empty,owner_id(),false,
                                       __ATOMIC_ACQUIRE,__ATOMIC_RELAXED);
}
void os_unfair_lock_lock_with_options(LabUnfair *lock,uint32_t options) {
    // Scheduling hints do not change ownership in this workload.
    (void)options;
    uint32_t self=owner_id(),seen=0;
    while(!__atomic_compare_exchange_n(&lock->owner,&seen,self,false,
                                        __ATOMIC_ACQUIRE,__ATOMIC_RELAXED)) {
        if((seen|1u)==self) __builtin_trap();
        uint32_t waiting=seen&~1u;
        if(seen==waiting || __atomic_compare_exchange_n(&lock->owner,&seen,waiting,false,
                                                        __ATOMIC_RELAXED,__ATOMIC_RELAXED)) {
            // XNU checks the value again before parking. A changed word retries.
            long rc=syscall6(515,UL_UNFAIR_LOCK,(long)lock,waiting,5000,0,0);
            if(rc<0 && rc!=-EINTR && rc!=-ETIMEDOUT)
                __builtin_trap();
        }
        seen=0;
    }
}
void os_unfair_lock_lock(LabUnfair *lock) {
    os_unfair_lock_lock_with_options(lock,0);
}
void os_unfair_lock_unlock(LabUnfair *lock) {
    os_unfair_lock_assert_owner(lock);
    uint32_t old=__atomic_exchange_n(&lock->owner,0,__ATOMIC_RELEASE);
    if(!(old&1)) {
        long rc=syscall6(516,UL_UNFAIR_LOCK|ULF_WAKE_ALL,(long)lock,0,0,0,0);
        if(rc && rc!=-ENOENT) __builtin_trap();
    }
}
void os_unfair_recursive_lock_lock_with_options(LabRecursive *r,uint32_t options) {
    if(!owned(&r->lock)) os_unfair_lock_lock_with_options(&r->lock,options);
    if(r->depth==UINT32_MAX) __builtin_trap();
    r->depth++;
}
void os_unfair_recursive_lock_unlock(LabRecursive *r) {
    os_unfair_lock_assert_owner(&r->lock);
    if(!r->depth) __builtin_trap();
    if(!--r->depth) os_unfair_lock_unlock(&r->lock);
}

void *malloc_type_calloc(size_t count,size_t size,uint64_t type) {
    size_t bytes;
    if(__builtin_mul_overflow(count,size,&bytes)) {
        *__error()=ENOMEM;
        return NULL;
    }
    void *ptr=malloc_type_malloc(bytes,type);
    return ptr?memset(ptr,0,bytes):NULL;
}

static long result(long rc) {
    if(rc>=0) return rc;
    *__error()=(int)-rc;
    return -1;
}
int access(const char *path,int mode) {
    return result(syscall6(33,(long)path,mode,0,0,0,0));
}
int open(const char *path,int flags,...) {
    va_list args;
    va_start(args,flags);
    int mode=(flags&O_CREAT)?va_arg(args,int):0;
    va_end(args);
    return result(syscall6(SYS_open,(long)path,flags,mode,0,0,0));
}
int openat(int fd,const char *path,int flags,...) {
    va_list args;
    va_start(args,flags);
    int mode=(flags&O_CREAT)?va_arg(args,int):0;
    va_end(args);
    return result(syscall6(463,fd,(long)path,flags,mode,0,0));
}
int close(int fd) { return result(syscall6(SYS_close,fd,0,0,0,0,0)); }
ssize_t read(int fd,void *buf,size_t count) {
    return result(syscall6(SYS_read,fd,(long)buf,count,0,0,0));
}
int fcntl(int fd,int cmd,...) {
    int arg=0;
    switch(cmd) {
        case F_GETFD: case F_GETFL: break;
        case F_DUPFD: case F_SETFD: case F_SETFL: {
            va_list args;
            va_start(args,cmd);
            arg=va_arg(args,int);
            va_end(args);
            break;
        }
        default: *__error()=EINVAL; return -1;
    }
    return result(syscall6(92,fd,cmd,arg,0,0,0));
}
_Static_assert(__DARWIN_64_BIT_INO_T,"stat64 layout required");
int stat(const char *path,struct stat *buf) {
    return result(syscall6(338,(long)path,(long)buf,0,0,0,0));
}
int fstat(int fd,struct stat *buf) {
    return result(syscall6(339,fd,(long)buf,0,0,0,0));
}
int fstatat(int fd,const char *path,struct stat *buf,int flags) {
    return result(syscall6(470,fd,(long)path,(long)buf,flags,0,0));
}
