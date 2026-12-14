// Dynamically supplied class. No image class references or native initializers.
@protocol InstanceClient
+ (id)alloc;
+ (id)new;
- (id)init;
- (id)retain;
- (oneway void)release;
- (id)autorelease;
- (unsigned long)retainCount;
- (unsigned long)hash;
- (signed char)isEqual:(id)other;
- (signed char)isMemberOfClass:(Class)cls;
@end

int instance_client(Class<InstanceClient> cls) {
    @autoreleasepool {
        id<InstanceClient> first=[[cls alloc] init];
        id<InstanceClient> second=[cls new];
        if(!first || !second) return 0;
        [second autorelease];
        unsigned long h=[first hash];
        id<InstanceClient> retained=[first retain];
        int ok=first==retained && first!=second && [first retainCount]==2 &&
               [first isEqual:first] && ![first isEqual:second] &&
               [second isMemberOfClass:cls] && [retained hash]==h;
        [retained release];
        [first release];
        return ok;
    }
}
