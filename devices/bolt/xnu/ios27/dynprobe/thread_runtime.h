// Two participants and one shared child in a private XNU process. Use the
// same custom-stack bsdthread ABI as the project's qemu-init threads test.
#include "thread_sync.h"
typedef struct { ClassRecord *isa; int value; } SharedChild;
static SharedChild *live;
static void **weak_slot;
static unsigned refs,loads,releases,nil_reads,deallocations,updates,errors;
static int final_value;
static long final_id;
static unsigned mutex;
#ifdef CLEANUP_TEST
#include "cleanup_rounds.h"
static void during_dealloc(void);
#else
static unsigned batches[2];
#endif

static void lock_shared(void) {
    unsigned free=0;
    if(__atomic_compare_exchange_n(&mutex,&free,1,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED)) return;
    while(__atomic_exchange_n(&mutex,2,__ATOMIC_ACQUIRE))
        syscall6(wait_call,compare_wait,(long)&mutex,2,2000,0,0);
}
static void unlock_shared(void) {
    if(__atomic_exchange_n(&mutex,0,__ATOMIC_RELEASE)==2)
        syscall6(wake_call,compare_wait,(long)&mutex,0,0,0,0);
}
void *class_createInstance(ClassRecord *cls,unsigned long extra) {
    if(cls!=child || extra || live) return 0;
    long address=syscall6(197,0,16384,3,0x1002,-1,0);
    if(address<=0) return 0;
    live=(SharedChild *)address;
    live->isa=cls;
    refs=1;
    return live;
}
void *objc_storeWeak(void **slot,void *object) {
    lock_shared();
#ifdef CLEANUP_TEST
    if((weak_slot && (weak_slot!=slot || *slot)) || !object || object!=live) errors++;
#else
    if(weak_slot || !object || object!=live) errors++;
#endif
    else { weak_slot=slot; *slot=object; }
    unlock_shared();
    return object;
}
void *objc_loadWeakRetained(void **slot) {
    lock_shared();
    void *object=*slot;
    if(slot!=weak_slot || object!=live) { errors++; object=0; }
    else if(object) { refs++; loads++; }
    else nil_reads++;
    unlock_shared();
    return object;
}
void note_dealloc(void *ptr,int value) {
    (void)ptr;
    final_id=syscall6(self_id,0,0,0,0,0,0);
    final_value=value;
    deallocations++;
#ifdef CLEANUP_TEST
    during_dealloc();
#endif
}
void objc_release(void *object) {
    if(!object) return;
    lock_shared();
    if(!refs || live!=object) { errors++; unlock_shared(); return; }
    releases++;
    if(--refs) { unlock_shared(); return; }
    // The shared slot and retain count change under the same lock. Run the
    // destructor outside it, before XNU releases the instance page.
    *weak_slot=0;
    live=0;
    unlock_shared();
    const RelativeMethod *m=lookup(root,"dealloc");
    if(m) {
        typedef void (*Destructor)(void *,const char *);
        Destructor fn=(Destructor)ptrauth_sign_unauthenticated(
            relative(&m->imp),ptrauth_key_function_pointer,0);
        fn(object,selector(m));
    }
    if(syscall6(73,(long)object,16384,0,0,0,0)) {
        lock_shared(); errors++; unlock_shared();
    }
}
// This client only uses strong stores to clear locals.
void objc_storeStrong(void **slot,void *value) {
    if(value) { lock_shared(); errors++; unlock_shared(); return; }
    void *old=*slot;
    *slot=0;
    objc_release(old);
}

static int send_instance(ClassRecord *receiver,const char *cmd,int arg) {
    if(!receiver) return 0;
    lock_shared();
    if((void *)receiver!=live || !refs) { errors++; unlock_shared(); return -100; }
    ClassRecord *cls=live->isa;
    const RelativeMethod *m=lookup(cls,cmd);
    if(!m) m=lookup(cls->parent,cmd);
    int result=invoke(m,receiver,cmd,arg);
    if(class_same(cmd,"bias:") && result!=(int)++updates) errors++;
    unlock_shared();
    return result;
}
// Called from the child override with the lock already held.
static int send_instance_super(const Super *s,const char *cmd,int arg) {
    if((void *)s->receiver!=live || s->current!=child) return -100;
    return invoke(lookup(child->parent,cmd),s->receiver,cmd,arg);
}

#ifdef CLEANUP_TEST
#include "cleanup_runtime.h"
#else
// Neither participant can run more than one 64-update batch ahead.
int sync_batch(unsigned role,unsigned batch) {
    publish(&batches[role],batch);
    return await_phase(&batches[1-role],batch);
}

int sync_phase(unsigned role,unsigned next) {
    publish(&phase[role],next);
    if(!await_phase(&phase[1-role],next)) return 0;
    // Both reads must complete before either anchor is released. The two
    // ordered tests additionally wait for the peer to drop its reference.
    if(next==3 && test_mode()<2 && role==(unsigned)(1-test_mode()))
        return await_phase(&phase[1-role],4);
    return 1;
}

#include "worker.h"

int collect_worker(int result) {
    if(!await_phase(&done,1) || worker_id<=0 || main_id<=0 || worker_id==main_id) return 179;
    if(worker_result!=result || phase[0]!=4 || phase[1]!=4) return 180;
    if(batches[0]!=7 || batches[1]!=7) return 185;
    STEP("two XNU thread IDs and seven batch barriers");
    if(errors || refs || live || !weak_slot || *weak_slot || nil_reads!=2 ||
       deallocations!=1 || releases!=loads+1 || loads!=updates+2 ||
       final_value!=(int)updates || (final_id!=main_id && final_id!=worker_id)) return 182;
    STEP("one dealloc and two nil reads");
    if(test_mode()==0 && final_id==worker_id) STEP("worker released last");
    else if(test_mode()==1 && final_id==main_id) STEP("main released last");
    else if(test_mode()==2) STEP("unordered final releases");
    else if(test_mode()==3 && updates==1023 && result==4) {
        STEP("short count rejected"); return 173;
    } else return 183;
    if(updates!=1024 || result!=5) return 184;
    STEP("1024 updates 1026 promotions 1027 releases");
    return result;
}
static int run_objects(void) { return exercise_threads(child); }
#endif
