// The compiler owns both C++ objects and their initialization guards. The
// fixture supplies two per-thread callback stacks for this single library.
typedef void (*ExitFn)(void *);
typedef struct {
    _Alignas(8) unsigned char bytes[18];
    unsigned started,count,order,draining;
    ExitFn functions[2];
    void *arguments[2],*pending;
} ExitState;
static ExitState locals[2];
static unsigned retired[2],promotions,paused;
static void stop_cleanup(void) __attribute__((noreturn));
static void stop_cleanup(void) {
    syscall6(SYS_exit,225,0,0,0,0,0);
    __builtin_unreachable();
}
static unsigned current_role(void) {
    long id=syscall6(self_id,0,0,0,0,0,0);
    if(id<=0 || (id!=main_id && id!=worker_id)) stop_cleanup();
    return id!=main_id;
}

void *_tlv_bootstrap(const uint64_t *descriptor) {
    unsigned role=current_role();
    ExitState *s=locals+role;
    // Four contiguous descriptors in the checked library, followed by
    // 16 initialized bytes. The two guard bytes start at zero in each slot.
    unsigned offset=descriptor[2];
    unsigned index=offset==0 ? 0 : offset==16 ? 1 : offset==8 ? 2 : 3;
    if(retired[role] || (index==3 && offset!=17)) stop_cleanup();
    if(!s->started) {
        const unsigned char *initial=(const unsigned char *)(descriptor+3*(4-index));
        for(unsigned i=0;i<16;i++) s->bytes[i]=initial[i];
        s->started=1;
    }
    return s->bytes+offset;
}
void _tlv_atexit(ExitFn fn,void *arg,void *image) {
    ExitState *s=locals+current_role();
    unsigned n=s->count;
    if(!fn || !image || !s->started || s->draining || n>=2 || arg!=s->bytes+8*n)
        stop_cleanup();
    s->functions[n]=fn;
    s->arguments[n]=arg;
    s->count=n+1;
}
__attribute__((noinline)) int announce(unsigned role,unsigned next,unsigned peer) {
    // Alternate the last arrival at the starting barrier. Neither side
    // waits for the competing operation itself in the unordered case.
    if(test_mode()==unordered && next%4==2 && role==(next/4)%2 &&
       !await_phase(&phase[1-role],next)) return 0;
    publish(&phase[role],next);
    return !peer || await_phase(&phase[1-role],peer);
}
static void during_dealloc(void) {
    if(!pause_in_dealloc(test_mode())) return;
    // The slot has already been zeroed. Keep the destructor on the stack
    // until the reader reports that its weak load completed.
    unsigned step=4*(deallocations-1)+3;
    if(final_id!=worker_id || !announce(1,step,step)) stop_cleanup();
    paused++;
}
int queue_final(void *object) {
    ExitState *s=locals+current_role();
    lock_shared();
    int ok=s==locals+1 && !s->pending && object && object==live && refs==1;
    if(ok) { s->pending=object; refs++; }
    unlock_shared();
    return ok;
}

void on_exit_record(unsigned kind,unsigned cookie) {
    unsigned role=current_role();
    ExitState *s=locals+role;
    if(!s->draining || cookie!=role+1 || kind!=s->count+1) stop_cleanup();
    s->order=s->order*10+kind;
    if(kind==2 && role==1) {
        void *pending=s->pending;
        if(!pending) stop_cleanup();
        s->pending=0;
        objc_release(pending);
        publish(&phase[1],4*count_rounds(test_mode()));
    }
}
static int finish_thread(unsigned role,int result) {
    ExitState *s=locals+role;
    if(current_role()!=role || retired[role] || s->draining || s->count!=2 ||
       !s->bytes[16] || !s->bytes[17]) return 226;
    s->draining=1;
    while(s->count) {
        unsigned n=--s->count;
        s->functions[n](s->arguments[n]);
    }
    if(s->order!=21 || s->pending) return 227;
    for(unsigned i=0;i<sizeof(*s);i++) ((volatile unsigned char *)s)[i]=0;
    retired[role]=1;
    return result;
}

#include "worker.h"

int check_round(unsigned i,int promoted) {
    unsigned n=i+1;
    int mode=test_mode();
    if((mode==promote_first && !promoted) || (pause_in_dealloc(mode) && promoted)) return 0;
    promotions+=promoted;
    // The worker waits for this round's acknowledgement before publishing
    // a new instance. The extra retain belongs to the final deferred release.
    return !errors && !refs && !live && weak_slot && !*weak_slot &&
           loads==promotions && nil_reads==2*n-promotions &&
           releases==n+promotions+(n==count_rounds(mode)) &&
           deallocations==n && updates==n && final_value==(int)n &&
           final_id==(promoted ? main_id : worker_id) &&
           paused==(pause_in_dealloc(mode) ? n : 0);
}
static int run_objects(void) {
    int result=finish_thread(0,exercise_threads(child));
    if(result!=5) return result;
    if(!await_phase(&done,1) || main_id==worker_id) return 228;
    int mode=test_mode();
    if(worker_result!=(mode==early ? 217 : 5)) return 229;
    if(!stack_gone()) return 234;
    for(unsigned r=0;r<2;r++) {
        if(!retired[r] || phase[r]!=4*count_rounds(mode)) return 231;
        const volatile unsigned char *bytes=(const volatile unsigned char *)&locals[r];
        for(unsigned i=0;i<sizeof(ExitState);i++) if(bytes[i]) return 232;
    }
    STEP("four C++ TLS destructors in reverse order on owning threads");
    STEP("worker deferred release and two cleared TLS blocks");
    STEP("worker stack reclaimed five pages");
    switch(mode) {
        case promote_first: STEP("128 promotions survived owner release"); break;
        case release_first: STEP("128 nil loads inside dealloc"); break;
        case unordered: {
            char counts[]="DYN unordered promoted 000 nil 000\n";
            unsigned a=promotions,b=rounds-promotions;
            for(unsigned i=0;i<3;i++) {
                counts[sizeof("DYN unordered promoted 000")-2-i]='0'+a%10;
                counts[sizeof(counts)-3-i]='0'+b%10;
                a/=10;
                b/=10;
            }
            note(counts,sizeof(counts)-1);
            break;
        }
        case early: STEP("early return released last owner and reader saw nil"); break;
        default: return 233;
    }
    STEP("one destruction per object and balanced references");
    return result;
}
