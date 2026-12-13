#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "reply.h"
static uint8_t source[2097152], wire[2097168];
static size_t count;
static int drop;
static int emit(const uint8_t *data,size_t n) {
    assert(n<=65536 && n<=sizeof(wire)-count);
    if (drop && count>=12) return 0;
    memcpy(wire+count,data,n);
    count+=n;
    return 1;
}
int main(void) {
    for (size_t i=0;i<sizeof(source);i++) source[i]=(uint8_t)(i*13);
    size_t sizes[]={1,18972,65535,65536,65537,2097152};
    for (size_t i=0;i<sizeof(sizes)/sizeof(*sizes);i++) {
        size_t n=sizes[i];
        count=0;
        assert(dispatch_log((const uint8_t*)"upload",6,source,n,emit)==1);
        char h[13];
        snprintf(h,sizeof h,"DATA%08x",(unsigned)n);
        assert(count==n+16 && !memcmp(h,wire,12) && !memcmp(source,wire+12,n));
        assert(!memcmp(wire+12+n,"OKAY",4));
    }
    const char *other[]={"","uploa","uploadx","download:00000001","reboot","boot","oem run","flash:boot"};
    for (size_t i=0;i<sizeof(other)/sizeof(*other);i++) {
        count=0;
        assert(!dispatch_log((const uint8_t*)other[i],strlen(other[i]),source,100,emit));
        assert(count==12 && !memcmp(wire,"FAILlog only",12));
    }
    count=0;
    assert(!dispatch_log((const uint8_t*)"upload",7,source,5,emit));
    assert(!dispatch_log((const uint8_t*)"upload",6,source,0,emit));
    assert(!dispatch_log((const uint8_t*)"upload",6,source,sizeof(source)+1,emit));
    count=0;drop=1;
    assert(dispatch_log((const uint8_t*)"upload",6,source,8,emit)==-1 && count==12);
    puts("PASS sizes, chunking, unsupported requests, limits and disconnect");
}
