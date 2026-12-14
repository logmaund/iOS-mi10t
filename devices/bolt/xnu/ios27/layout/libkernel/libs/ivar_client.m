// Let Clang choose the real ARM64 calling convention for integer and FP sends.
@protocol Fixture
+ (id)alloc;
- (oneway void)release;
@end
@protocol SignedEvent <Fixture>
- (id)initWithType:(long long)t;
- (long long)type;
@end
@protocol Element <Fixture>
- (id)initWithType:(unsigned long long)t;
- (unsigned long long)type;
@end
@protocol Setting <Fixture>
- (id)initWithPrecedence:(unsigned long long)p;
- (unsigned long long)precedence;
@end
@protocol Vector <Fixture>
- (id)initWithX:(double)x y:(double)y z:(double)z;
- (double)x;
- (double)y;
- (double)z;
@end
int ivar_client(Class<Fixture> event,Class<Fixture> element,
                Class<Fixture> setting,Class<Fixture> motion) {
    long long negative=-0x123456789abcLL;
    unsigned long long high=0xfedcba9876543210ULL;
    id<SignedEvent> a=[(id<SignedEvent>)[event alloc] initWithType:negative];
    id<Element> b=[(id<Element>)[element alloc] initWithType:high];
    id<Setting> c=[(id<Setting>)[setting alloc] initWithPrecedence:high-1];
    id<Vector> d=[(id<Vector>)[motion alloc] initWithX:-1.5 y:0.125 z:12345.75];
    int ok=a && b && c && d && [a type]==negative && [b type]==high &&
           [c precedence]==high-1 && [d x]==-1.5 && [d y]==0.125 && [d z]==12345.75;
    [d release]; [c release]; [b release]; [a release];
    return ok;
}
