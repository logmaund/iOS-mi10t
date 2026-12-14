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
@implementation BoltRoot
#ifdef OBJECT_TEST
- (int)probe:(int)x { return value+x; }
- (int)bias:(int)x { value+=x; return value; }
#if defined(POOL_TEST) || defined(THREAD_TEST)
- (void)dealloc { note_dealloc(self,value); }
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
