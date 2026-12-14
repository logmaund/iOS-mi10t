// Single-threaded ARC subset for pools.m. Each weak registration refers to
// one live stack variable. Teardown removes it before the page is unmapped.
static void **weak_slots[3];
static unsigned stores,cleared,destroyed,reads,empty_reads;
static void *pending[2];
static unsigned marks[2],depth,queued,pushes,pops,destruction;
extern int exercise_pools(ClassRecord *,ClassRecord *);

void *objc_storeWeak(void **addr,void *object) {
    unsigned available=3;
    stores++;
    for(unsigned i=0;i<3;i++) {
        if(weak_slots[i]==addr) weak_slots[i]=0;
        if(!weak_slots[i]) available=i;
    }
    *addr=0;
    if(!object) return 0;
    if(!owner(object) || available==3) { invalid++; return 0; }
    weak_slots[available]=addr;
    *addr=object;
    return object;
}
void objc_destroyWeak(void **addr) {
    destroyed++;
    for(unsigned i=0;i<3;i++) if(weak_slots[i]==addr) weak_slots[i]=0;
    *addr=0;
}
void *objc_loadWeakRetained(void **addr) {
    if(!*addr) { empty_reads++; return 0; }
    for(unsigned i=0;i<3;i++) if(weak_slots[i]==addr) {
        reads++;
        return objc_retain(*addr);
    }
    invalid++;
    return 0;
}

void *objc_autoreleasePoolPush(void) {
    if(depth==2) { invalid++; return 0; }
    pushes++;
    marks[depth]=queued;
    return marks+depth++;
}
void *objc_autorelease(void *object) {
    if(!depth || queued==2 || !owner(object)) { invalid++; return 0; }
    pending[queued++]=object;
    return object;
}
void defer_release(void *object) {
    objc_autorelease(objc_retain(object));
}
#ifdef BOLT_CLASS_LIBRARY
#include "../arm64-objc/ownership.h"
#endif
void objc_autoreleasePoolPop(void *token) {
    if(!depth || token!=marks+depth-1) { invalid++; return; }
    unsigned stop=marks[--depth];
    pops++;
    while(queued>stop) {
        void *object=pending[--queued];
        pending[queued]=0;
#ifdef BOLT_CLASS_LIBRARY
        // x8 releases the child, x25 the parent. In held mode the child
        // has another strong owner until after the inner pool drains.
        unsigned op=object==owners[1].object ? release_x8 : release_x25;
        if(!call_register(op,object,0)) invalid++;
#else
        objc_release(object);
#endif
    }
}

// Called by the compiled -dealloc implementation while the ivar is readable.
void note_dealloc(void *ptr,int value) {
    if(ptr==owners[1].object && destruction==0 && value==3) {
        destruction=1;
        STEP("child dealloc");
    } else if(ptr==owners[0].object && destruction==1 && value==10) {
        destruction=2;
        STEP("root dealloc");
    } else invalid++;
}
static void finish_instance(void *ptr) {
    // Both classes use the same root implementation.
    const RelativeMethod *m=lookup(root,"dealloc");
    if(!m) { invalid++; return; }
    typedef void (*Destructor)(void *,const char *);
    Destructor fn=(Destructor)ptrauth_sign_unauthenticated(
        relative(&m->imp),ptrauth_key_function_pointer,0);
    fn(ptr,selector(m));
    for(unsigned i=0;i<3;i++) if(weak_slots[i] && *weak_slots[i]==ptr) {
        *weak_slots[i]=0;
        weak_slots[i]=0;
        cleared++;
    }
}
#ifdef BOLT_CLASS_LIBRARY
static int (*inspect_objects)(void *,void *);
#endif
int pool_checkpoint(unsigned next) {
    if(invalid || next!=stage+1 || stores!=4 || allocated!=2 || pushes!=2) return 0;
    stage=next;
    unsigned held=test_mode()==3;
    if(stage==1) {
        if(depth!=2 || queued!=2 || owners[0].refs!=1 || owners[1].refs!=1+held ||
           cleared || freed || reads!=3) return 0;
        STEP("two pools three weak slots");
#ifdef BOLT_CLASS_LIBRARY
        if(!check_ownership() || !inspect_objects(owners[0].object,owners[1].object)) return 0;
#endif
    } else if(stage==2) {
        if(depth!=1 || queued!=1 || owners[0].refs!=1 || owners[1].refs!=held ||
           cleared!=1-held || freed!=1-held) return 0;
        if(held) STEP("strong owner outlives inner pool");
    } else if(stage==3) {
        if(depth!=1 || freed!=1 || cleared!=1 || owners[0].refs!=1 ||
           owners[1].refs || empty_reads!=1 || reads!=5+held) return 0;
        STEP("inner weak nil outer and moved live");
#ifdef BOLT_CLASS_LIBRARY
        if(owners[1].object || !inspect_objects(owners[0].object,0)) return 0;
#endif
    } else if(stage==4) {
        if(depth || freed!=2 || cleared!=3 || empty_reads!=4) return 0;
        STEP("all weak slots nil");
    } else return 0;
    return 1;
}
static int run_objects(void) {
    int result=exercise_pools(root,child);
    if(invalid || owners[0].refs || owners[1].refs || depth || queued ||
       pops!=2 || pushes!=2 || freed!=2 || destruction!=2 || destroyed!=3 ||
       cleared!=3 || weak_slots[0] || weak_slots[1] || weak_slots[2] ||
       releases!=allocated+retains) return 158;
    if(test_mode()==4 && result==150 && stage==1) {
        STEP("early return drained both pools");
        return result;
    }
    if(stage!=4 || (result!=5 && result!=7)) return 159;
    STEP("dealloc and pool ownership balanced");
    return result;
}
