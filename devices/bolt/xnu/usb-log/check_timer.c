#include <assert.h>
#include <stdio.h>
#include "bolt_timer.h"
int main(void) {
    const unsigned d=0x17a00000, r=0x17a60000;
    assert(bolt_timer_id("bolt",5,d,r)==19);
    assert(bolt_timer_id("bolt",4,d,r)==27);
    assert(bolt_timer_id("boltx",5,d,r)==27);
    assert(bolt_timer_id(NULL,5,d,r)==27);
    assert(bolt_timer_id("bolt",5,0,r)==27);
    assert(bolt_timer_id("bolt",5,d,0)==27);
    assert(bolt_timer_id("qemu-virt",10,0x8000000,0x80a0000)==27);
    assert(bolt_timer_id("apollo",7,d,r)==27);
    puts("PASS timer selection for Bolt, QEMU, Apollo, missing name and wrong controller addresses");
}
