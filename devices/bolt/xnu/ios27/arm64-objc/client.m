// A separate Objective-C executable. All message sends use Clang's stubs.
// The library lends its ARC-owned instances only for the duration of inspect.
#include "init.h"
#include "../dynprobe/classes.h"
extern int run_probe(int (*inspect)(void *,void *));
static int (*volatile run)(int (*)(void *,void *))=run_probe;
static int inspect(void *a,void *b);
static int observed;

static inline __attribute__((always_inline)) int app_report(const char *s,unsigned length) {
    long fd=syscall6(SYS_open,(long)"/dev/console",O_WRONLY|0x20000,0,0,0,0);
    if(fd<0) return 0;
    long n=syscall6(SYS_write,fd,(long)s,length,0,0,0);
    syscall6(SYS_close,fd,0,0,0,0,0);
    return n==length;
}
#define REPORT(s) app_report("DYN " s "\n",sizeof("DYN " s))

int main(void) {
    if(!REPORT("main entered")) return 137;
    int value=run(inspect);
    if(value!=5 && value!=7) return value;
    if([BoltRoot probe:2]!=3 || [BoltChild bias:3]!=5) return 138;
    int from_class=[BoltChild probe:2];
    if(from_class!=value || observed!=from_class) return 139;
    if(from_class==5) REPORT("app class and instance agree 5");
    else REPORT("app class and instance agree 7");
    return 52+from_class;
}

static int inspect(void *a,void *b) {
    BoltRoot *outer=a;
    BoltChild *inner=b;
    if([outer probe:1]!=11) return 0;
    if(!inner) return [inner probe:9]==0 && REPORT("app nil returns zero");
    observed=[inner probe:0];
    if([inner bias:4]!=7 || [inner probe:0]!=observed+4 || [inner bias:-4]!=3) return 0;
    return (observed==5 || observed==7) && REPORT("app changed and restored child ivar");
}
