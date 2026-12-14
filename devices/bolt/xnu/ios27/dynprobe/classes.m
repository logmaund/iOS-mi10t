// No Foundation or system Objective-C runtime. The test implements only the
// class methods and message signatures exercised here.
__attribute__((objc_root_class))
@interface BoltRoot
+ (void)load;
+ (int)probe:(int)x;
+ (int)bias:(int)x;
@end

@interface BoltChild : BoltRoot
+ (void)load;
+ (int)probe:(int)x;
@end

extern void note_load(unsigned step);
@implementation BoltRoot
+ (void)load { note_load(1); }
+ (int)probe:(int)x { return x+1; }
+ (int)bias:(int)x { return x+2; }
@end

@implementation BoltChild
+ (void)load { note_load(BAD_LOAD ? 9 : 2); }
+ (int)probe:(int)x { return [super probe:x]+EXTRA; }
@end

int exercise_classes(void) {
    if([BoltRoot probe:1]!=2) return -1;
    int overridden=[BoltChild probe:2];
    if([BoltChild bias:3]!=5) return -1;
    return overridden;
}
