// ARC emits the strong promotion and clears both locals on return. Only the
// worker's last pending release lives beyond the return of participate().
#include "classes.h"
#include "cleanup_rounds.h"
extern id class_createInstance(Class cls,unsigned long extra) __attribute__((ns_returns_retained));
extern int test_mode(void);
extern int launch_worker(void);
extern int touch_records(unsigned role);
extern int announce(unsigned role,unsigned phase,unsigned wait_for);
extern int queue_final(void *object);
extern int check_round(unsigned index,int promoted);
static __weak BoltRoot *shared;
static Class child_class;

int participate(unsigned role) {
    int mode=test_mode();
    unsigned limit=count_rounds(mode);
    if(!role || !touch_records(role) || !announce(1,1,0)) return 213;
    for(unsigned i=0;i<limit;i++) {
        unsigned base=4*i;
        BoltRoot *owner=class_createInstance(child_class,0);
        if(!owner || [owner bias:i+1]!=(int)i+1) return 214;
        shared=owner;
        if(i+1==limit) {
            if(!queue_final((__bridge void *)owner)) return 215;
            owner=0;
        }
        if(!announce(1,base+2,base+(mode==promote_first ? 3 : 2))) return 216;
        if(mode==early) return 217;
        if(i+1==limit) break;
        owner=0;
        if(!announce(1,base+4,base+4)) return 218;
    }
    return 5;
}

int exercise_threads(Class cls) {
    child_class=cls;
    int mode=test_mode();
    if(!launch_worker() || !touch_records(0)) return 219;
    for(unsigned i=0;i<count_rounds(mode);i++) {
        unsigned base=4*i;
        if(!announce(0,base+2,base+(pause_in_dealloc(mode) ? 3 : 2))) return 220;
        BoltRoot *held __attribute__((objc_precise_lifetime))=shared;
        int promoted=held!=0;
        if(!announce(0,base+3,base+4)) return 221;
        // The worker has released its last owner. A successful promotion
        // must still be callable. A nil read can never become live again.
        if(promoted && [held probe:0]!=(int)i+3) return 222;
        held=0;
        if(shared || !check_round(i,promoted)) return 223;
        if(!announce(0,base+4,0)) return 224;
    }
    return 5;
}
