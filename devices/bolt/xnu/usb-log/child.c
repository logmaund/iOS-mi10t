// Freestanding second program. Only report success to the parent after a real Darwin sysctl.
#include "init.h"
__attribute__((noreturn)) void start(void) {
    const char name[] = "kern.ostype";
    const char expected[] = "Darwin";
    char os[32];
    size_t size = sizeof os;
    int ok = syscall6(SYS_getpid,0,0,0,0,0,0)>1 &&
        syscall6(39 /* getppid */,0,0,0,0,0,0)==1 &&
        syscall6(SYS_sysctlbyname,(long)name,sizeof name-1,(long)os,(long)&size,0,0)==0 &&
        size==sizeof expected;
    for (size_t i=0; ok && i<sizeof expected; ++i) ok = os[i]==expected[i];
    syscall6(SYS_exit,ok?53:1,0,0,0,0,0);
    __builtin_unreachable();
}
