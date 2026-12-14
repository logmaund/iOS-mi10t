// Native comparison for the freestanding Objective-C client. This executable
// only runs on the build Mac and uses its Foundation and Objective-C runtime.
#import <Foundation/Foundation.h>
#include <stdio.h>

extern unsigned long objc_client(id,unsigned long,id);
extern unsigned long objc_vectors(id,id);
static int destroyed;

@interface Witness : NSObject
@end
@implementation Witness
- (void)dealloc {
    destroyed++;
    [super dealloc];
}
@end

@interface Accumulator : NSObject {
    unsigned long sum;
}
- (unsigned long)advance:(unsigned long)n;
- (unsigned long)total;
@end
@implementation Accumulator
- (instancetype)init {
    self=[super init];
    if(self) sum=1;
    return self;
}
- (unsigned long)advance:(unsigned long)n { return sum+=n; }
- (unsigned long)total { return sum; }
@end

@interface DoubleAccumulator : Accumulator
@end
@implementation DoubleAccumulator
- (unsigned long)advance:(unsigned long)n { return [super advance:2*n]; }
@end

int main(void) {
    @autoreleasepool {
        Accumulator *a=[[Accumulator alloc] init];
        DoubleAccumulator *b=[DoubleAccumulator new];
        if(objc_client(nil,123,nil)!=0 || objc_client(a,5,[Witness new])!=12 ||
           destroyed!=1 || objc_client(b,7,nil)!=30) return 1;
        unsigned long digest=objc_vectors(a,b);
        if(digest!=0xc84a0a14db8c3f25UL || a.total!=0x6158c1897ce39ac6UL ||
           b.total!=0xc2b18312f9c7358fUL) return 2;
        [a release];
        [b release];
        printf("PASS native Objective-C client, temporary released, 256 calls %lx\n",digest);
    }
    return 0;
}
