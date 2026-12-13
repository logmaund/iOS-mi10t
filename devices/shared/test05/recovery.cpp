// Shared host/EFI regression test. No real GPU, kernel or device registers.
#include <stdint.h>
#include <stddef.h>
#include "NativeHalfCodes.h"
static uint8_t lut[32768];
static unsigned halfMode=1;
static void *IOMalloc(size_t n) { return n==sizeof lut ? lut : nullptr; }
static void IOFree(void *,size_t) {}
static void PE_parse_boot_argn(const char *,unsigned *value,size_t) { *value=halfMode; }
#include "conversion.inc"

struct OriginalLegacySwapRequest { unsigned id; };
static uint64_t native_legacy_early_failures,waiterGeneration;
static uint64_t native_gop_gpu_waiter_generation(){return waiterGeneration;}
static const int kIOReturnSuccess=0;
static void native_legacy_transfer_observed(int,const OriginalLegacySwapRequest*,uint64_t){}
static void native_legacy_gpu_fallback_observed(int){}

struct Display {
    bool kicking=false,rekick=false,transferred=false,gpuBypass=false,gpuRetired=false;
    uint32_t gpuConsecutiveFailures=0;
    uint64_t gpuWaiterGeneration=0,gpuLength=0;
    const OriginalLegacySwapRequest *gpuRequest=nullptr,*pending=nullptr;
    unsigned cpu=0,offers=0,last=0,completed=0;
    bool bad=false;
    void armVsync(){}
    void finishTransfer(const OriginalLegacySwapRequest *,bool){
        // This harness uses early retirement exclusively.
        bad=true;
    }
    // Substitute a one-deep transport. Ownership and generation logic come
    // from the exported kickSwapQueue and finishGpuSwap methods.
    void kickOnce(){
        if(transferred || !pending)return;
        auto r=pending;
        pending=nullptr;
        if(gpuBypass){
            ++cpu;
            last=r->id;
            kickSwapQueue();
        } else {
            ++offers;
            transferred=true;
            gpuRetired=true;
            gpuRequest=r;
        }
    }
    void submit(const OriginalLegacySwapRequest *r){
        if(pending){bad=true;return;}
        pending=r;
        kickSwapQueue();
    }
    void complete(int status,bool updated=true){
        if(!gpuRequest){bad=true;return;}
        if(!status){
            ++completed;
            if(updated)last=gpuRequest->id;
        }
        finishGpuSwap(status);
    }
#include "recovery.inc"
};

static const OriginalLegacySwapRequest requests[]={{1},{101},{102},{103},{2},{3},{4},{5}};
static Display d;
extern "C" int advance(unsigned step) {
    if(step==1){
        waiterGeneration=1;
        d=Display{};
        d.submit(&requests[0]);
        d.complete(0);
    } else if(step==2){
        for(unsigned i=1;i<=3;i++){
            d.submit(&requests[i]);d.complete(-1);
            if(d.last!=1 || d.cpu || d.gpuConsecutiveFailures!=i)return 0;
        }
        if(!d.gpuBypass)return 0;
        d.submit(&requests[4]);
    } else if(step==3){
        d.submit(&requests[5]);
    } else if(step==4 || step==5){
        if(step==4)++waiterGeneration;
        d.submit(&requests[step+2]);d.complete(0);
    } else return 0;
    unsigned cpu=step==1 ? 0 : step==2 ? 1 : 2;
    unsigned offers=step==1 ? 1 : step<=3 ? 4 : step+1;
    return !d.bad && !d.pending && !d.transferred && !d.gpuRequest && d.cpu==cpu &&
        d.offers==offers && d.last==step && d.gpuBypass==(step==2 || step==3);
}

// Five cells show a monotonic frame marker. RGB channels use exact half values
// 0 and 1. This renders into ordinary RAM before the firmware blit.
static uint64_t pixel(unsigned id,unsigned x,unsigned y,unsigned w,unsigned h){
    constexpr uint64_t dark=0, cyan=0x3c003c000000ULL, green=0x3c000000ULL;
    if(y<h/8 || y>=h-h/8 || x%(w/5)<w/80 || x%(w/5)>=w/5-w/80)return dark;
    if(x/(w/5)>=id)return dark;
    return id==5?green:cyan;
}
extern "C" int draw(unsigned id,uint64_t *src,uint32_t *dst,unsigned w,unsigned h,unsigned pitch,unsigned stride){
    if(id<1 || id>5 || w<80 || w%5 || h<8 || pitch<w || stride<w || pitch>4096 || stride>4096 || h>4096)return 0;
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)src[y*pitch+x]=pixel(id,x,y,w,h);
    return convertHalfRows(dst,uint64_t(stride)*4*h,stride*4,src,uint64_t(pitch)*8*h,pitch*8,w,h);
}

#ifdef HOST
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
static void delayed(){
    Display z;
    waiterGeneration=1;
    z.submit(&requests[0]);z.complete(0);
    z.submit(&requests[4]);z.submit(&requests[5]);
    ++waiterGeneration;
    for(int i=0;i<60;i++)z.kickSwapQueue();
    assert(z.transferred && z.last==1 && z.pending==&requests[5] && z.gpuRequest==&requests[4]);
    assert(z.gpuWaiterGeneration==1 && !z.gpuBypass && z.gpuConsecutiveFailures==0);
    z.complete(-1); // Simulate explicit abandonment, then the queued frame can progress.
    assert(z.last==3 && z.cpu==1 && !z.transferred && !z.bad);
    z.submit(&requests[6]);z.complete(0);
    assert(z.last==4 && z.gpuWaiterGeneration==2 && !z.bad);
    z.submit(&requests[7]);z.complete(0,false);
    assert(z.completed==3 && z.last==4 && !z.transferred && !z.bad);
    puts("PASS: 60 kicks held on outstanding swap, explicit failure released it; stale success distinguished");
}

int main(int argc,char **argv){
    assert(argc==6);
    unsigned w=atoi(argv[1]),h=atoi(argv[2]),pitch=atoi(argv[3]),stride=atoi(argv[4]);
    halfMode=atoi(argv[5]);
    delayed();
    const uint32_t guard=0x4d21aabb;
    const uint64_t pad=0x5a5a5a5a5a5a5a5aULL;
    std::vector<uint64_t> source(pitch*h,pad);
    std::vector<uint32_t> dest(stride*h+2,guard);
    uint32_t *out=dest.data()+1;
    for(unsigned id=1;id<=5;id++){
        assert(advance(id));
        assert(draw(id,source.data(),out,w,h,pitch,stride));
        for(unsigned y=0;y<h;y++){
            for(unsigned x=0;x<w;x++){
                bool filled=y>=h/8 && y<h-h/8 && x<id*(w/5) && x%(w/5)>=w/80 && x%(w/5)<w/5-w/80;
                uint32_t expected=!filled ? 0xff000000u : id==5 ? 0xff00ff00u : 0xff00ffffu;
                assert(out[stride*y+x]==expected);
            }
            for(unsigned x=w;x<stride;x++)assert(out[stride*y+x]==guard);
            for(unsigned x=w;x<pitch;x++)assert(source[pitch*y+x]==pad);
        }
        assert(dest.front()==guard && dest.back()==guard);
    }
    const uint64_t a=((h-1)*stride+w)*4,b=((h-1)*pitch+w)*8;
    assert(!convertHalfRows(out,a-1,stride*4,source.data(),b,pitch*8,w,h));
    assert(!convertHalfRows(out,a,stride*4,source.data(),b-1,pitch*8,w,h));
    // Cross-check every binary16 channel pattern against the GPU-side reference.
    std::vector<uint64_t> samples(65536);
    std::vector<uint32_t> values(65536);
    for(unsigned i=0;i<65536;i++)samples[i]=i*0x100010001ULL;
    assert(convertHalfRows(values.data(),262144,1024,samples.data(),524288,2048,256,256));
    for(unsigned i=0;i<65536;i++)assert(values[i]==0xff000000u+native_half::code(i,halfMode==2)*0x10101u);
    printf("PASS: %ux%u input pitch %u output stride %u mode %u, 5 frames, padding and 65536 patterns\n",w,h,pitch,stride,halfMode);
}
#endif
