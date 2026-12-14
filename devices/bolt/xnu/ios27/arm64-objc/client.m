// A separate Objective-C executable. All message sends use Clang's stubs.
// The library lends its ARC-owned instances only for the duration of inspect.
#include "init.h"
#include "../dynprobe/classes.h"
extern Class object_getClass(id);
extern Class class_getSuperclass(Class);
extern const char *class_getName(Class);
extern _Bool class_isMetaClass(Class);
extern Class objc_getClass(const char *);
extern Class objc_opt_class(id);
extern id objc_opt_self(id);
extern char base_meta __asm__("_OBJC_METACLASS_$_NSObject");
static int check_graph(void);
typedef int (*ProbeRegister)(unsigned,void *,void *);
typedef void *(*AllocateInstance)(Class,unsigned long);
typedef struct { void *receiver; Class current; } Super;
extern unsigned long empty_cache[] __asm__("__objc_empty_cache");
extern void *allocate_instance(Class,unsigned long) __asm__("_class_createInstance");
extern void *retain_instance(void *) __asm__("_objc_retain");
extern void release_instance(void *) __asm__("_objc_release");
extern int super_probe(const Super *,SEL,int) __asm__("_objc_msgSendSuper2");
extern int probe_register(unsigned,void *,void *);
extern int run_probe(int (*)(void *,void *),ProbeRegister,AllocateInstance,const void *);
static __typeof__(run_probe) *volatile run=run_probe;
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

#ifdef JOB_SERVICE
#include "../services/worker.h"
#elif defined(XPC_SERVICE)
#include "../xpc/provider.h"
#elif defined(MACH_SERVICE)
#include "../mach/worker.h"
#endif

int main(void) {
    if(!REPORT("main entered")) return 137;
#ifdef JOB_SERVICE
    Request first;
    int error=receive_job(&first);
    if(error) return error;
#endif
    if(!check_graph() || !REPORT("class and metaclass graph verified")) return 140;
    int value=run(inspect,probe_register,allocate_instance,empty_cache);
    if(value!=5 && value!=7) return value;
    if([BoltRoot probe:2]!=3 || [BoltChild bias:3]!=5) return 138;
    int from_class=[BoltChild probe:2];
    if(from_class!=value || observed!=from_class) return 139;
    if(from_class==5) REPORT("app class and instance agree 5");
    else REPORT("app class and instance agree 7");
#ifdef JOB_SERVICE
    return serve(first);
#elif defined(XPC_SERVICE)
    return serve_dictionary();
#elif defined(MACH_SERVICE)
    return serve_mach();
#else
    return 52+from_class;
#endif
}

static int same_text(const char *a,const char *b) {
    while(*a && *a==*b) { a++; b++; }
    return *a==*b;
}

static int check_graph(void) {
    Class base=[NSObject class],root=[BoltRoot class],child=[BoltChild class];
    Class bm=object_getClass(base),rm=object_getClass(root),cm=object_getClass(child);
    if(!base || !root || !child || base==root || root==child || child==base ||
       objc_getClass("NSObject")!=base || objc_getClass("BoltRoot")!=root ||
       objc_getClass("BoltChild")!=child || objc_getClass("UnknownClass")) return 0;
    if(!same_text(class_getName(child),"BoltChild") || !same_text(class_getName(rm),"BoltRoot") ||
       !same_text(class_getName(base),"NSObject") || !same_text(class_getName(0),"")) return 0;
    if(class_getSuperclass(child)!=root || class_getSuperclass(root)!=base ||
       class_getSuperclass(base) || class_getSuperclass(0)) return 0;
    if(!class_isMetaClass(cm) || !class_isMetaClass(rm) || !class_isMetaClass(bm) ||
       class_isMetaClass(root) || class_isMetaClass(0) || bm!=(Class)&base_meta ||
       object_getClass(cm)!=bm || object_getClass(rm)!=bm || object_getClass(bm)!=bm ||
       class_getSuperclass(cm)!=rm || class_getSuperclass(rm)!=bm || class_getSuperclass(bm)!=base)
        return 0;
    return objc_opt_class(child)==child && objc_opt_self(root)==[BoltRoot self] &&
           !object_getClass(0) && !objc_opt_self(0) && !objc_opt_class(0);
}

static int inspect(void *a,void *b) {
    BoltRoot *outer=a;
    BoltChild *inner=b;
    Class root=[BoltRoot class],child=[BoltChild class];
    if([outer probe:1]!=11 || object_getClass(outer)!=root || [outer class]!=root ||
       ![outer isKindOfClass:[NSObject class]] || [outer isKindOfClass:child]) return 0;
    if([inner self]!=inner || objc_opt_self(inner)!=inner ||
       [inner class]!=object_getClass(inner) || objc_opt_class(inner)!=[inner class]) return 0;
    if(!inner) return [inner probe:9]==0 && REPORT("app nil returns zero");
    if([inner class]!=child || ![inner isKindOfClass:root] || ![inner isKindOfClass:child] ||
       ![inner isKindOfClass:[NSObject class]] || [inner isKindOfClass:0] ||
       !REPORT("live instances agree on class self and ancestry")) return 0;
    Super context={b,child};
    if(super_probe(&context,@selector(probe:),2)!=5 || retain_instance(b)!=b) return 0;
    release_instance(b);
    if(!REPORT("app superclass and ordinary ownership calls passed")) return 0;
    observed=[inner probe:0];
    if([inner bias:4]!=7 || [inner probe:0]!=observed+4 || [inner bias:-4]!=3) return 0;
    return (observed==5 || observed==7) && REPORT("app changed and restored child ivar");
}
