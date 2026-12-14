// ARC client for two live instances. The C helper schedules one extra owner
// for release by the innermost pool. All local lifetime operations use ARC.
#include "classes.h"
#ifdef BOLT_CLASS_LIBRARY
// Use the allocation entry bound by the executable.
#define class_createInstance allocate_from_app
#endif
extern id class_createInstance(Class cls,unsigned long extra) __attribute__((ns_returns_retained));
extern int test_mode(void);
extern void defer_release(void *object);
extern int pool_checkpoint(unsigned stage);

int exercise_pools(Class root,Class child) {
    __weak BoltRoot *outer=0;
    __weak BoltRoot *inner=0;
    __weak BoltRoot *moved=0;
    BoltRoot *held __attribute__((objc_precise_lifetime))=0;
    int mode=test_mode(),result=0;
    @autoreleasepool {
        BoltRoot *a=class_createInstance(root,0);
        if(!a || [a bias:10]!=10) return 151;
        outer=a;
        defer_release((__bridge void *)a);
        @autoreleasepool {
            BoltChild *b=class_createInstance(child,0);
            if(!b || [b bias:3]!=3) return 152;
            inner=b;
            moved=b;
            moved=a;
            if(mode==3) held=b;
            defer_release((__bridge void *)b);
            a=0;
            b=0;
            result=[inner probe:0];
            if([outer probe:0]!=10 || [moved probe:0]!=10) return 161;
            if(!pool_checkpoint(1)) return 153;
            if(mode==4) return 150;
        }
        if(!pool_checkpoint(2)) return 154;
        if(mode==3) {
            if([inner probe:0]!=result) return 155;
            held=0;
        }
        if(inner || [outer probe:0]!=10 || [moved probe:0]!=10) return 163;
        if(!pool_checkpoint(3)) return 156;
    }
    if(outer || moved || inner) return 164;
    if(!pool_checkpoint(4)) return 157;
    return result;
}
