// Project fixtures only. Each initializer reports from inside the library and
// advances its own private state. The interpreter never writes this word.
#include "init.h"

#if FIRST_LIBRARY
#define NAME "Alpha"
#define DIGIT 1
#else
#define NAME "Beta"
#define DIGIT 3
#endif
static volatile unsigned state __attribute__((section("__DATA,__state")))=0;
static void log_step(const char *message, unsigned len) {
    long fd=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    if(fd<0) return;
    syscall6(SYS_write,fd,(long)message,len,0,0,0);
    syscall6(SYS_close,fd,0,0,0,0,0);
}
#define NOTE(n) log_step("DYN " NAME " " n "\n",sizeof("DYN " NAME " " n))
__attribute__((constructor(101))) static void first(void) {
    state=state*10+DIGIT;
    NOTE("first");
}
__attribute__((constructor(102))) static void second(void) {
    state=state*10+(WRONG_STATE ? 9 : DIGIT+1);
    NOTE("second");
}
