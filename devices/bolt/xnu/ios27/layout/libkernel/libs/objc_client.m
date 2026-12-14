// Keep the receiver dynamic so both architectures emit real selector sends.
// Clang also emits the pool boundaries surrounding these sends.
@protocol LabAccumulator
- (unsigned long)advance:(unsigned long)amount;
- (unsigned long)total;
@end

extern id objc_autorelease(id);

unsigned long objc_client(id<LabAccumulator> receiver,unsigned long amount,id temporary) {
    @autoreleasepool {
        if(temporary) objc_autorelease(temporary);
        unsigned long value=[receiver advance:amount];
        return value+[receiver total];
    }
}

// Run unchanged on the Mac's native runtime and both guest profiles.
// Initial totals follow advance:5 on the base and advance:7 on the child.
unsigned long objc_vectors(id<LabAccumulator> base,id<LabAccumulator> child) {
    unsigned long a=6,b=15,h=0xcbf29ce484222325UL;
    for(unsigned long i=0;i<128;i++) {
        unsigned long d=i*0x9e3779b97f4a7c15UL;
        a+=d;
        b+=2*d;
        unsigned long x=objc_client(base,d,(id)0),y=objc_client(child,d,(id)0);
        if(x!=2*a || y!=2*b) return 0;
        h=(h^x)*1099511628211UL;
        h=(h^y)*1099511628211UL;
    }
    return h;
}
