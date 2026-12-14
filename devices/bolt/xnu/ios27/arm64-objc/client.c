// A classic non-lazy import. The same executable runs with every test library.
#include "init.h"
extern int run_probe(void);
static int (*volatile run)(void)=run_probe;
int main(void) {
    long fd=syscall6(SYS_open,(long)"/dev/console",O_WRONLY|0x20000,0,0,0,0);
    if(fd<0) return 137;
    const char line[]="DYN main entered\n";
    syscall6(SYS_write,fd,(long)line,sizeof(line)-1,0,0,0);
    syscall6(SYS_close,fd,0,0,0,0,0);
    int value=run();
    return value==5 || value==7 ? 52+value : value;
}
