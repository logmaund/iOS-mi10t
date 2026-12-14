__attribute__((objc_root_class))
#ifdef BOLT_CLASS_LIBRARY
@interface NSObject { Class isa; }
+ (void)load;
+ (Class)class;
- (Class)class;
+ (id)self;
- (id)self;
- (void)dealloc;
- (_Bool)isKindOfClass:(Class)cls;
@end
@interface BoltRoot : NSObject
#else
@interface BoltRoot
#endif
#ifdef OBJECT_TEST
{
#ifndef BOLT_CLASS_LIBRARY
    Class isa;
#endif
    int value;
}
- (int)probe:(int)x;
- (int)bias:(int)x;
#if defined(POOL_TEST) || defined(THREAD_TEST)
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
