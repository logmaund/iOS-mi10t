// A local, single-threaded runtime for two scalar-only project classes.
// A separate page per instance makes final release observable through XNU.
typedef struct {
    ClassRecord *isa;
    int value;
} Instance;
_Static_assert(__builtin_offsetof(Instance,value)==8,"test ivar offset");
typedef struct { Instance *object; unsigned refs; } Owner;
static Owner owners[2];
static unsigned allocated,retains,releases,freed,invalid,stage;
static unsigned instance_sends,nil_sends,instance_super,instance_inherited;
#ifdef POOL_TEST
static void finish_instance(void *ptr);
enum { owner_limit=3 };
#else
extern int exercise_objects(ClassRecord *,ClassRecord *);
enum { owner_limit=2 };
#endif
extern int test_mode(void);

static Owner *owner(void *ptr) {
    for(unsigned i=0;i<2;i++)
        if(ptr && owners[i].object==ptr && owners[i].refs) return owners+i;
    return 0;
}

void *class_createInstance(ClassRecord *cls,unsigned long extra) {
    if((cls!=root && cls!=child) || extra) { invalid++; return 0; }
    Owner *slot=owners+(cls==child);
    if(slot->object || slot->refs) { invalid++; return 0; }
    if(cls==child && test_mode()==1) {
        STEP("second allocation declined");
        return 0;
    }
    enum { map_call=197,read_write=3,private_anon=0x1002 };
    long address=syscall6(map_call,0,16384,read_write,private_anon,-1,0);
    if(address<=0) return 0;
    Instance *object=(Instance *)address;
    if(object->value) invalid++;
    object->isa=cls;
    slot->object=object;
    slot->refs=1;
    allocated++;
    return object;
}

void *objc_retain(void *ptr) {
    if(!ptr) return 0;
    Owner *slot=owner(ptr);
    if(!slot || slot->refs>=owner_limit) { invalid++; return 0; }
    slot->refs++;
    retains++;
    return ptr;
}
void objc_release(void *ptr) {
    if(!ptr) return;
    Owner *slot=owner(ptr);
    if(!slot) { invalid++; return; }
    releases++;
    if(--slot->refs) return;
#ifdef POOL_TEST
    finish_instance(ptr);
#endif
    slot->object=0;
    if(syscall6(73,(long)ptr,16384,0,0,0,0)) { invalid++; return; }
    freed++;
}
void objc_storeStrong(void **destination,void *value) {
    void *old=*destination;
    if(old==value) return;
    *destination=objc_retain(value);
    objc_release(old);
}

#ifndef POOL_TEST
int checkpoint(unsigned next) {
    if(invalid || next!=stage+1 || allocated!=2 || retains!=1) return 0;
    stage=next;
    if(owners[0].refs!=(next<3) || owners[1].refs!=(next==1 ? 2u : next<4) ||
       releases!=next-1 || freed!=(next<3 ? 0u : next-2)) return 0;
    switch(next) {
        case 1: STEP("two objects and one retained alias"); break;
        case 2: STEP("alias is sole child owner"); break;
        case 3: STEP("root freed while child live"); break;
        case 4: STEP("child freed"); break;
        default: return 0;
    }
    return 1;
}

#endif

static int send_instance(ClassRecord *receiver,const char *cmd,int arg) {
    if(!receiver) { nil_sends++; return 0; }
    Owner *slot=owner(receiver);
    if(!slot) { invalid++; return -100; }
    instance_sends++;
    ClassRecord *cls=slot->object->isa;
    const RelativeMethod *m=lookup(cls,cmd);
    if(!m && cls==child) {
        instance_inherited++;
        m=lookup(cls->parent,cmd);
    }
    return invoke(m,receiver,cmd,arg);
}
static int send_instance_super(const Super *s,const char *cmd,int arg) {
    Owner *slot=owner(s->receiver);
    if(!slot || slot->object->isa!=child || s->current!=child) {
        invalid++;
        return -100;
    }
    instance_super++;
    return invoke(lookup(child->parent,cmd),s->receiver,cmd,arg);
}

#ifdef POOL_TEST
#include "pool_runtime.h"
#else
static int run_objects(void) {
    int result=exercise_objects(root,child);
    // Check after ARC has cleared all locals, even on an early return.
    if(invalid || owners[0].refs || owners[1].refs || freed!=allocated ||
       releases!=allocated+retains) return 147;
    if(result==140 && allocated==1 && !retains && !stage && test_mode()==1) {
        STEP("allocation rollback clean");
        return 140;
    }
    if(result==143 && allocated==2 && retains==1 && stage==2 && test_mode()==2) {
        STEP("extra owner detected and cleaned up");
        return 143;
    }
    if(stage!=4 || allocated!=2 || retains!=1 || releases!=3 ||
       instance_sends!=6 || nil_sends!=1 || instance_super!=1 || instance_inherited!=2 ||
       (result!=5 && result!=7)) return 148;
    STEP("instance dispatch and ARC balanced");
    return result;
}
#endif
