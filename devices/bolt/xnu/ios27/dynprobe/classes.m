// No Foundation or system Objective-C runtime. The test implements only the
// class methods and message signatures exercised here.
#include "classes.h"

extern void note_load(unsigned step);
#if defined(POOL_TEST) || defined(THREAD_TEST)
extern void note_dealloc(void *object,int last_value);
#endif
#ifdef OBJECT_TEST
int test_mode(void) { return TEST_MODE; }
#endif
#ifdef BOLT_CLASS_LIBRARY
// Project root for the ARM64 experiment. No Foundation dependency.
extern Class object_getClass(id obj);
extern Class class_getSuperclass(Class cls);
@implementation NSObject
+ (void)load { note_load(3); }
+ (Class)class { return self; }
- (Class)class { return object_getClass(self); }
+ (id)self { return self; }
- (id)self { return self; }
- (void)dealloc { }
- (_Bool)isKindOfClass:(Class)cls {
    for(Class c=object_getClass(self);c;c=class_getSuperclass(c))
        if(c==cls) return 1;
    return 0;
}
@end
#endif
@implementation BoltRoot
#ifdef OBJECT_TEST
- (int)probe:(int)x { return value+x; }
- (int)bias:(int)x { value+=x; return value; }
#if defined(POOL_TEST) || defined(THREAD_TEST)
- (void)dealloc {
    note_dealloc(self,value);
#ifdef BOLT_CLASS_LIBRARY
    [super dealloc];
#endif
}
#endif
#endif
+ (void)load { note_load(1); }
+ (int)probe:(int)x { return x+1; }
+ (int)bias:(int)x { return x+2; }
@end

@implementation BoltChild
#ifdef OBJECT_TEST
- (int)probe:(int)x { return [super probe:x]+EXTRA; }
#endif
+ (void)load { note_load(BAD_LOAD ? 9 : 2); }
+ (int)probe:(int)x { return [super probe:x]+EXTRA; }
@end

int exercise_classes(void) {
    if([BoltRoot probe:1]!=2) return -1;
    int overridden=[BoltChild probe:2];
    if([BoltChild bias:3]!=5) return -1;
    return overridden;
}
