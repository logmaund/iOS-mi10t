#include <cassert>
#include <cstdio>
#include <CommonCrypto/CommonHMAC.h>
#include "menu.h"

static bool sign(const uint8_t *input,size_t n,uint8_t *out){
    uint8_t test[32]={};
    CCHmac(kCCHmacAlgSHA256,test,sizeof(test),input,n,out);
    return true;
}
int main(){
    using namespace menu;
    uint8_t d[20]={},request[17];
    d[8]=Armed;
    Challenge c;
    assert(usage(1)==0x52 && usage(2)==0x51 && usage(3)==0x28);
    for(unsigned a=0;a<256;a++) assert(bool(usage(a))==(a>=1 && a<=3));
    for(unsigned a=1;a<=3;a++){
        assert(fread(request,1,17,stdin)==17 && request[0]==a);
        c.issue(1,d);
        assert(c.consume(3000,request,17,sign)==a);
        assert(!c.consume(3000,request,17,sign));
        c.issue(1,d);
        assert(!c.consume(3001,request,17,sign));
        c.issue(1,d);
        assert(!c.consume(2,request,16,sign));
        c.issue(1,d);
        request[4]^=1;
        assert(!c.consume(2,request,17,sign));
        request[4]^=1;
        c.issue(1,d);
        request[0]=4;
        assert(!c.consume(2,request,17,sign));
        request[0]=a;
        d[8]=Disk;
        c.issue(1,d);
        assert(!c.consume(2,request,17,sign));
        d[8]=Armed;
        d[19]=1;
        c.issue(1,d);
        assert(!c.consume(2,request,17,sign));
        d[19]=0;
    }
    assert(!stop(89999,0x7f0000,false,false));
    assert(stop(90000,0,false,false) && stop(0,0,true,false) && stop(0,0,false,true));
    for(unsigned i=0;i<19;i++) assert(stop(0,1u<<(i<16?i:i+7),false,false));
    Gate gate;
    assert(gate.step(1,0,false,false,false,true,false)==Waiting);
    assert(gate.step(2,0,false,false,true,true,false)==Suspended);
    assert(gate.step(3,0,false,false,true,false,false)==Endpoint);
    assert(gate.step(4,0,false,false,true,false,true)==Settling);
    assert(gate.step(303,0,false,false,true,false,true)==Settling);
    assert(gate.step(304,0,false,false,true,false,true)==Ready);
    assert(gate.step(305,0,true,false,true,false,true)==Removed);
    assert(gate.step(306,0,false,false,true,false,true)==Removed);
    assert(Gate().step(90000,0,false,false,true,false,true)==Expired);
    assert(Gate().step(501,1,false,false,true,false,true)==StartedEFI);
    assert(Gate().step(501,0,false,true,true,false,true)==Cancelled);
    puts("Menu policy and Mac packet compatibility passed");
}
