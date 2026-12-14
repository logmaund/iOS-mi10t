__attribute__((objc_root_class))
@interface BoltRoot
#ifdef OBJECT_TEST
{
    Class isa;
    int value;
}
- (int)probe:(int)x;
- (int)bias:(int)x;
#ifdef POOL_TEST
- (void)dealloc;
#endif
#endif
+ (void)load;
+ (int)probe:(int)x;
+ (int)bias:(int)x;
@end

@interface BoltChild : BoltRoot
#ifdef OBJECT_TEST
- (int)probe:(int)x;
#endif
+ (void)load;
+ (int)probe:(int)x;
@end
