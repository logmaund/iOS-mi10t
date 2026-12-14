// This is the same ARC code on both threads. No pool operations take a role.
#include "classes.h"
extern id class_createInstance(Class cls,unsigned long extra) __attribute__((ns_returns_retained));
extern void defer_release(void *object);
extern int test_mode(void);
extern Class pool_class(unsigned which);
extern int pool_stage(unsigned phase);
extern int begin_local(unsigned role);
extern int end_local(int result);
extern int launch_worker(void);
extern int collect_worker(int result);

static int nested(unsigned role) {
    __weak BoltRoot *outer=0;
    __weak BoltRoot *inner=0;
    int seed=10+100*role;
    @autoreleasepool {
        BoltRoot *a=class_createInstance(pool_class(0),0);
        if(!a || [a bias:seed]!=seed) return 190;
        outer=a;
        defer_release((__bridge void *)a);
        a=0;
        @autoreleasepool {
            BoltChild *b=class_createInstance(pool_class(1),0);
            if(!b || [b bias:seed+1]!=seed+1) return 191;
            inner=b;
            defer_release((__bridge void *)b);
            b=0;
            if(!pool_stage(1)) return 192;
            if(test_mode()==4 && role==1) return 193;
            if([inner probe:0]!=seed+3 || [outer probe:0]!=seed) return 194;
        }
        if(inner || [outer probe:0]!=seed) return 195;
        if(!pool_stage(2)) return 196;
        if([outer probe:0]!=seed) return 197;
    }
    if(outer || inner) return 198;
    return 5;
}
int participate(unsigned role) {
    if(!begin_local(role)) return 199;
    return end_local(nested(role));
}
int exercise_threads(Class ignored) {
    (void)ignored;
    if(!launch_worker()) return 200;
    return collect_worker(participate(0));
}
