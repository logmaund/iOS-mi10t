#include "init.h"
// Self-contained application for the QEMU RAM root. The compiler handles all
// authentication. The test never changes a pointer representation or prints one.
__asm__(".globl _start\n_start:\n\tmov x0, sp\n\tand sp, x0, #-16\n\tb _probe\n");

static long output;
#define PRINT(s) syscall6(SYS_write,output,(long)(s "\n"),sizeof(s),0,0,0)
__attribute__((noreturn)) static void finish(int n) {
    syscall6(SYS_exit,n,0,0,0,0,0);
    __builtin_unreachable();
}
#include "callbacks.h"
__attribute__((noreturn)) void probe(void) {
    output=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    if(output<0) finish(92);
    finish(check_callbacks());
}
