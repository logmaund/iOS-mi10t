#include "bolt.h"
#include "init.h"
extern int main(int argc, char **argv);
__asm__(".globl _start\n_start:\n\tmov x0, sp\n\tand sp, x0, #-16\n\tb _bolt_start\n");
__attribute__((noreturn)) void bolt_start(long *args) {
    // PID 1's console need not have stdout's descriptor number.
    long fd=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    if(fd>=0 && fd!=1) {
        syscall6(90 /* dup2 */,fd,1,0,0,0,0);
        syscall6(SYS_close,fd,0,0,0,0,0);
    }
    int status=main((int)args[0], (char **)(args+1));
    syscall6(SYS_exit,status,0,0,0,0,0);
    __builtin_unreachable();
}
