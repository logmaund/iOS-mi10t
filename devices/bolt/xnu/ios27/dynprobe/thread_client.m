// ARC owns the starting reference and each thread's anchor. Each message in
// the loop also performs its own temporary strong load of the shared weak slot.
#include "classes.h"
extern id class_createInstance(Class cls,unsigned long extra) __attribute__((ns_returns_retained));
extern int test_mode(void);
extern int launch_worker(void);
extern int sync_batch(unsigned role,unsigned batch);
extern int sync_phase(unsigned role,unsigned phase);
extern int collect_worker(int main_result);
static __weak BoltRoot *shared;

int participate(unsigned role) {
    BoltRoot *anchor __attribute__((objc_precise_lifetime))=shared;
    if(!anchor || !sync_phase(role,1)) return 170;
    unsigned rounds=512-(role==1 && test_mode()==3);
    int last=0;
    for(unsigned i=0;i<rounds;i++) {
        int next=[shared bias:1];
        if(next<=last) return 171;
        last=next;
        if((i+1)%64==0 && i+1<512 && !sync_batch(role,(i+1)/64)) return 185;
    }
    if(!sync_phase(role,2)) return 172;
    int result=[anchor probe:-1021];
    if(!sync_phase(role,3)) return 174;
    anchor=0;
    if(!sync_phase(role,4)) return 175;
    if(shared) return 176;
    return result;
}

int exercise_threads(Class cls) {
    BoltRoot *start=class_createInstance(cls,0);
    if(!start) return 177;
    shared=start;
    if(!launch_worker()) return 178;
    // The worker holds an anchor before we drop the publishing reference.
    start=0;
    return collect_worker(participate(0));
}
