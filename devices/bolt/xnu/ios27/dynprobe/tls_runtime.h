// Private two-thread fixture. A single Darwin TLV descriptor names the pool
// state. XNU thread identity selects the backing block on every lookup.
#include "thread_sync.h"
#include "tls_state.h"
#include "worker.h"

static PoolState storage[2];
static PoolState *addresses[2];
static void *inner_tokens[2];
// Track the observed order independently of the phase barriers.
// Each thread writes its own row, which the main thread reads after done.
static unsigned sequence_number,destroyed_at[2][2];
static unsigned started[2],checked[2],retired[2],rejected[2];
_Static_assert(sizeof(PoolState)==112,"TLS template size");

PoolState *_tlv_bootstrap(const unsigned char *descriptor) {
    long id=syscall6(self_id,0,0,0,0,0,0);
    unsigned index=id==main_id ? 0 : 1;
    if(id<=0 || (index && id!=worker_id) || retired[index]) {
        syscall6(SYS_exit,201,0,0,0,0,0);
        __builtin_unreachable();
    }
    PoolState *s=storage+index;
    if(!started[index]) {
        // The host validates this descriptor's offset and adjacent template.
        for(unsigned i=0;i<sizeof(*s);i++) ((unsigned char *)s)[i]=descriptor[24+i];
        started[index]=1;
    }
    return s;
}

int begin_local(unsigned role) {
    PoolState *s=current_pools();
    if(s->magic!=POOL_MAGIC || s->owner || s->queued || s->depth || s->freed) return 0;
    s->owner=syscall6(self_id,0,0,0,0,0,0);
    s->role=role;
    s->magic+=1+role;
    addresses[role]=s;
    return s==storage+role && s->owner==(role ? worker_id : main_id);
}
ClassRecord *pool_class(unsigned index) { return index ? child : root; }
static int find_object(PoolState *s,void *object) {
    for(int i=0;i<2;i++) if(object && s->objects[i]==object && s->refs[i]) return i;
    s->invalid++;
    return -1;
}
void *class_createInstance(ClassRecord *cls,unsigned long extra) {
    PoolState *s=current_pools();
    unsigned i=cls==child;
    if((!i && cls!=root) || extra || s->objects[i] || s->depth!=i+1) return 0;
    long addr=syscall6(197,0,16384,3,0x1002,-1,0);
    if(addr<=0) return 0;
    *(ClassRecord **)addr=cls;
    s->objects[i]=(void *)addr;
    s->refs[i]=1;
    return (void *)addr;
}
static int send_instance(ClassRecord *receiver,const char *cmd,int arg) {
    if(!receiver) return 0;
    int i=find_object(current_pools(),receiver);
    if(i<0) return -100;
    const RelativeMethod *m=lookup(i ? child : root,cmd);
    if(!m && i) m=lookup(root,cmd);
    return invoke(m,receiver,cmd,arg);
}
static int send_instance_super(const Super *sup,const char *cmd,int arg) {
    if(sup->current!=child || find_object(current_pools(),sup->receiver)!=1) return -100;
    return invoke(lookup(root,cmd),sup->receiver,cmd,arg);
}
void note_dealloc(void *object,int value) {
    PoolState *s=current_pools();
    int i=object==s->objects[1];
    if(object!=s->objects[i] || s->destruction!=(unsigned)(1-i) ||
       value!=10+100*(int)s->role+i || syscall6(self_id,0,0,0,0,0,0)!=s->owner)
        s->invalid++;
    destroyed_at[s->role][i]=__atomic_add_fetch(&sequence_number,1,__ATOMIC_RELAXED);
    s->destruction++;
}
void objc_release(void *object) {
    if(!object) return;
    PoolState *s=current_pools();
    int i=find_object(s,object);
    if(i<0 || --s->refs[i]) return;
    const RelativeMethod *m=lookup(root,"dealloc");
    if(!m) { s->invalid++; return; }
    typedef void (*Destructor)(void *,const char *);
    Destructor fn=(Destructor)ptrauth_sign_unauthenticated(relative(&m->imp),ptrauth_key_function_pointer,0);
    fn(object,selector(m));
    if(s->weak[i]) { *s->weak[i]=0; s->weak[i]=0; }
    s->objects[i]=0;
    if(syscall6(73,(long)object,16384,0,0,0,0)) s->invalid++;
    else s->freed++;
}
void objc_storeStrong(void **slot,void *value) {
    // The client only emits strong stores for clearing its two locals.
    if(value) { current_pools()->invalid++; return; }
    void *old=*slot;
    *slot=0;
    objc_release(old);
}
void *objc_storeWeak(void **slot,void *object) {
    PoolState *s=current_pools();
    int i=find_object(s,object);
    if(i<0 || s->weak[i]) { s->invalid++; return 0; }
    s->weak[i]=slot;
    *slot=object;
    return object;
}
void *objc_loadWeakRetained(void **slot) {
    if(!*slot) return 0;
    PoolState *s=current_pools();
    int i=find_object(s,*slot);
    if(i<0 || s->weak[i]!=slot) { s->invalid++; return 0; }
    s->refs[i]++;
    return *slot;
}
void objc_destroyWeak(void **slot) {
    PoolState *s=current_pools();
    for(int i=0;i<2;i++) if(s->weak[i]==slot) s->weak[i]=0;
    *slot=0;
}

void *objc_autoreleasePoolPush(void) {
    PoolState *s=current_pools();
    if(s->depth==2) { s->invalid++; return 0; }
    unsigned d=s->depth++;
    s->pushes++;
    s->marks[d]=s->queued;
    if(d==1) inner_tokens[s->role]=s->marks+d;
    return s->marks+d;
}
void *objc_autorelease(void *object) {
    PoolState *s=current_pools();
    if(!s->depth || s->queued>=2 || find_object(s,object)<0) { s->invalid++; return 0; }
    s->pending[s->queued++]=object;
    return object;
}
void defer_release(void *object) {
    PoolState *s=current_pools();
    int i=find_object(s,object);
    if(i>=0) { s->refs[i]++; objc_autorelease(object); }
}
static int pop_checked(void *token) {
    PoolState *s=current_pools();
    if(!s->depth || token!=s->marks+s->depth-1) return 0;
    unsigned stop=s->marks[--s->depth];
    s->pops++;
    while(s->queued>stop) {
        void *object=s->pending[--s->queued];
        s->pending[s->queued]=0;
        objc_release(object);
    }
    return 1;
}
void objc_autoreleasePoolPop(void *token) {
    if(!pop_checked(token)) current_pools()->invalid++;
}

int pool_stage(unsigned next) {
    PoolState *s=current_pools();
    unsigned role=s->role,peer=1-role;
    int mode=test_mode();
    if(next<1 || next>2 || s!=addresses[role] || s->invalid ||
       s->magic!=POOL_MAGIC+1+role || s->depth!=3-next || s->queued!=3-next ||
       s->freed!=next-1 || s->refs[0]!=1 || s->refs[1]!=2-next) return 0;
    publish(&phase[role],next);
    if(!await_phase(&phase[peer],next)) return 0;
    if(next==1 && mode==3) {
        if(pop_checked(inner_tokens[peer]) || s->depth!=2 || s->queued!=2) return 0;
        rejected[role]=1;
        publish(&checked[role],1);
        if(!await_phase(&checked[peer],1)) return 0;
    }
    // In ordered runs the first thread drains its inner pool first and
    // its outer pool last. In early-return mode the worker exits both scopes.
    if(mode<2 && ((next==1 && role!=(unsigned)mode) || (next==2 && role==(unsigned)mode)))
        return await_phase(&phase[peer],next+1);
    if(mode==4 && !role && next==1) return await_phase(&phase[peer],3);
    return 1;
}
int end_local(int result) {
    PoolState *s=current_pools();
    unsigned role=s->role;
    if(s!=addresses[role] || s->invalid || s->depth || s->queued || s->refs[0] || s->refs[1] ||
       s->weak[0] || s->weak[1] || s->pushes!=2 || s->pops!=2 || s->freed!=2 ||
       s->destruction!=2 || s->magic!=POOL_MAGIC+1+role) result=202;
    for(unsigned i=0;i<sizeof(*s);i++) ((volatile unsigned char *)s)[i]=0;
    retired[role]=1;
    publish(&phase[role],3);
    return result;
}
static int run_objects(void) {
    return exercise_threads(child);
}
int collect_worker(int result) {
    if(!await_phase(&done,1) || main_id<=0 || worker_id<=0 || main_id==worker_id) return 203;
    if(result!=5 || worker_result!=(test_mode()==4 ? 193 : 5)) return 204;
    if(!retired[0] || !retired[1] || addresses[0]==addresses[1] || inner_tokens[0]==inner_tokens[1])
        return 205;
    for(unsigned role=0;role<2;role++) {
        const volatile unsigned char *bytes=(const volatile unsigned char *)&storage[role];
        for(unsigned i=0;i<sizeof(PoolState);i++) if(bytes[i]) return 208;
        if(!destroyed_at[role][1] || destroyed_at[role][1]>=destroyed_at[role][0]) return 209;
    }
    if(__atomic_load_n(&sequence_number,__ATOMIC_RELAXED)!=4) return 210;
    int mode=test_mode();
    if(mode==0 || mode==1) {
        // The thread that drops its child first must drop its root last.
        if(destroyed_at[mode][1]!=1 || destroyed_at[mode][0]!=4) return 211;
    }
    if(mode==4 && destroyed_at[1][0]>=destroyed_at[0][1]) return 212;
    STEP("two distinct TLS blocks and pool stacks");
    switch(mode) {
        case 0: STEP("main inner first worker outer first"); break;
        case 1: STEP("worker inner first main outer first"); break;
        case 2: STEP("unordered pool drains"); break;
        case 3:
            if(!rejected[0] || !rejected[1]) return 206;
            STEP("both foreign pool tokens rejected");
            break;
        case 4: STEP("worker returned early main pools intact"); break;
        default: return 207;
    }
    STEP("four deallocs on owning threads and two TLS cleanups");
    return result;
}
