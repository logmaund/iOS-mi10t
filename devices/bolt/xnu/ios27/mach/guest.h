#pragma once
#include "protocol.h"
__asm__(".globl _start\n_start:\n\tmov x0, sp\n\tand sp, x0, #-16\n\tb _probe\n");
__attribute__((noreturn)) static void finish(int status) {
    syscall6(SYS_exit,status,0,0,0,0,0);
    __builtin_unreachable();
}
static inline void log_line(const char *line,unsigned n) {
    long fd=syscall6(SYS_open,(long)"/dev/console",O_WRONLY|0x20000,0,0,0,0);
    if(fd<0 || syscall6(SYS_write,fd,(long)line,n,0,0,0)!=n) finish(91);
    syscall6(SYS_close,fd,0,0,0,0,0);
}
#define LOG(s) log_line("IPC " s "\n",sizeof("IPC " s))
