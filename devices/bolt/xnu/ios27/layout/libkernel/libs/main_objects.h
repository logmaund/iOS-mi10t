// Two dynamically registered classes. Use the same relative-method reader
// and signed class fields as the project dylib. Slots are filled at startup
// because this interpreter has no self-rebases.
#ifdef LAB_OBJC_RUNTIME
#include "objc_runtime.h"
#ifdef LAB_TAGGED
#include "tagged.h"
static bool lab_immortal(const void *obj) {
#ifdef LAB_INSTANCES
    if(lab_proxy_key(obj)) return true;
#endif
    return lab_is_tagged(obj) || lab_class_record(obj);
}
#else
#define lab_immortal lab_class_record
#endif
#else
#include "../../../dynprobe/class_lookup.h"
typedef struct { ClassRecord *isa; unsigned refs; } Counter;
#endif
static ClassRecord base_counter,derived_counter;
static ReadOnly base_info,derived_info;
static union { Methods list; unsigned char room[sizeof(Methods)+2*sizeof(RelativeMethod)]; }
    base_list,derived_list;
static const char *transform_name,*adjust_name;
static unsigned direct_hits,inherited_hits,nil_hits;

static int transform_base(ClassRecord *obj,const char *cmd,int value) {
    CHECK(((Counter *)obj)->isa==&base_counter && cmd==transform_name);
    return value+1;
}
static int transform_derived(ClassRecord *obj,const char *cmd,int value) {
    CHECK(((Counter *)obj)->isa==&derived_counter && cmd==transform_name);
    return value*2;
}
static int adjust_base(ClassRecord *obj,const char *cmd,int value) {
    CHECK(((Counter *)obj)->isa==&derived_counter && cmd==adjust_name);
    return value+3;
}
static void set_relative(int32_t *field,const void *value) {
    intptr_t offset=(intptr_t)value-(intptr_t)field;
    CHECK(offset && offset==(int32_t)offset);
    *field=(int32_t)offset;
}
static void install_method(Methods *list,const char **name,Message fn) {
    CHECK(list->count<2);
    list->flags=0x8000000c;
    RelativeMethod *m=&list->entries[list->count++];
    set_relative(&m->name,name);
    set_relative(&m->types,"i20@0:8i16");
    set_relative(&m->imp,ptrauth_strip(fn,ptrauth_key_function_pointer));
}
static void register_counters(void) {
    transform_name="transform:";
    adjust_name="adjust:";
    install_method(&base_list.list,&transform_name,transform_base);
    install_method(&base_list.list,&adjust_name,adjust_base);
    install_method(&derived_list.list,&transform_name,transform_derived);
    base_info.methods=&base_list.list;
    derived_info.methods=&derived_list.list;
    base_counter.ro=&base_info;
    derived_counter.ro=&derived_info;
    derived_counter.parent=&base_counter;
    CHECK(!lookup(&derived_counter,adjust_name) && !lookup(&base_counter,"missing:"));
}
static int send_counter(Counter *target,const char *cmd,int value) {
    if(!target) { nil_hits++; return 0; }
    for(ClassRecord *cls=target->isa;cls;cls=cls->parent) {
        const RelativeMethod *m=lookup(cls,cmd);
        if(!m) continue;
        CHECK(selector(m)==cmd && class_same(relative(&m->types),"i20@0:8i16"));
        if(cls==target->isa) direct_hits++;
        else inherited_hits++;
        Message imp=(Message)ptrauth_sign_unauthenticated(relative(&m->imp),ptrauth_key_function_pointer,0);
        return imp((ClassRecord *)target,cmd,value);
    }
    stop(__LINE__);
}
// The compiler's selector stubs reserve x1. Only the spelling is fixed here.
int send_transform(Counter *,void *,int) __asm__("_objc_msgSend$transform:");
int send_transform(Counter *obj,void *unused,int value) {
    return send_counter(obj,transform_name,value);
}
int send_adjust(Counter *,void *,int) __asm__("_objc_msgSend$adjust:");
int send_adjust(Counter *obj,void *unused,int value) {
    return send_counter(obj,adjust_name,value);
}

// An independent lock serializes weak promotion with final release. Slots
// are addresses in live stack frames and heap blocks, never unowned objects.
static LabLock refs_lock;
// Proxy ownership lives outside the instance's cache-sized storage.
// Only touch the selected counter while holding refs_lock.
static unsigned *ref_field(Counter *obj) {
#ifdef LAB_INSTANCES
    if(lab_proxy_key(obj->isa)) {
        unsigned *count=lab_instance_refs(obj);
        CHECK(count);
        return count;
    }
#endif
    return &obj->refs;
}
#ifdef LAB_INSTANCES
unsigned lab_retain_count(Counter *obj) {
    lab_lock(&refs_lock);
    unsigned count=*ref_field(obj);
    lab_unlock(&refs_lock);
    return count;
}
#endif
static Counter **weak_slots[16];
static unsigned zeroed,live_loads,empty_loads,destroyed,copied;
static Counter *new_counter(ClassRecord *cls) {
    Counter *obj=mfm_alloc(sizeof(*obj));
    CHECK(obj);
    obj->isa=cls;
    obj->refs=1;
    return obj;
}
static void register_weak(Counter **slot,Counter *obj) {
    *slot=obj;
    if(!obj) return;
#ifdef LAB_OBJC_RUNTIME
    if(lab_immortal(obj)) return;
#endif
    CHECK(*ref_field(obj));
    for(unsigned i=0;i<16;i++) if(!weak_slots[i]) {
        weak_slots[i]=slot;
        return;
    }
    stop(__LINE__);
}
Counter *objc_retain(Counter *obj) {
    if(!obj) return NULL;
#ifdef LAB_OBJC_RUNTIME
    if(lab_immortal(obj)) return obj;
#endif
    lab_lock(&refs_lock);
    unsigned *count=ref_field(obj);
#ifdef LAB_TEARDOWN
    if(!*count && lab_class_has_dealloc(obj->isa)) {
        lab_unlock(&refs_lock);
        return obj;
    }
#endif
    CHECK(*count && *count!=~0u);
    (*count)++;
    lab_unlock(&refs_lock);
    return obj;
}
void objc_release(Counter *obj) {
    if(!obj) return;
#ifdef LAB_OBJC_RUNTIME
    if(lab_immortal(obj)) return;
    bool queue_object=obj->isa==&base_counter || obj->isa==&derived_counter;
#endif
    lab_lock(&refs_lock);
    unsigned *count=ref_field(obj);
#ifdef LAB_TEARDOWN
    if(!*count && lab_class_has_dealloc(obj->isa)) {
        lab_unlock(&refs_lock);
        return;
    }
#endif
    CHECK(*count);
    bool last=!--*count;
    if(last) {
        for(unsigned i=0;i<16;i++) {
            Counter **slot=weak_slots[i];
            if(slot && *slot==obj) {
                *slot=NULL;
                weak_slots[i]=NULL;
                zeroed++;
            }
        }
#ifdef LAB_OBJC_RUNTIME
        if(queue_object)
#endif
        {
            CHECK(obj->isa==(destroyed ? &derived_counter : &base_counter));
            destroyed++;
        }
    }
    lab_unlock(&refs_lock);
#ifdef LAB_OBJC_RUNTIME
    if(last && !queue_object) {
#ifdef LAB_TEARDOWN
        // Count zero and weak-slot clearing are published under refs_lock.
        // A method may reenter release or arrange deferred disposal.
        lab_last_release(obj);
#else
        lab_dispose(obj);
#endif
        return;
    }
#endif
    if(last) mfm_free(obj);
}
Counter *objc_initWeak(Counter **slot,Counter *obj) {
    lab_lock(&refs_lock);
    register_weak(slot,obj);
    lab_unlock(&refs_lock);
    return obj;
}
void objc_copyWeak(Counter **dest,Counter **src) {
    lab_lock(&refs_lock);
    register_weak(dest,*src);
    copied++;
    lab_unlock(&refs_lock);
}
void objc_destroyWeak(Counter **slot) {
    lab_lock(&refs_lock);
    for(unsigned i=0;i<16;i++) if(weak_slots[i]==slot) {
        weak_slots[i]=NULL;
        *slot=NULL;
        break;
    }
#ifdef LAB_OBJC_RUNTIME
    if(lab_immortal(*slot)) *slot=NULL;
#endif
    CHECK(!*slot);
    lab_unlock(&refs_lock);
}
Counter *objc_loadWeakRetained(Counter **slot) {
    lab_lock(&refs_lock);
    Counter *obj=*slot;
#ifdef LAB_OBJC_RUNTIME
    if(lab_immortal(obj)) {
        lab_unlock(&refs_lock);
        return obj;
    }
#endif
    if(obj) {
        unsigned *count=ref_field(obj);
        CHECK(*count && *count!=~0u);
        (*count)++;
        live_loads++;
    } else empty_loads++;
    lab_unlock(&refs_lock);
    return obj;
}

#ifdef LAB_OBJC_RUNTIME
// Remove the previous registration under the same lock used to zero slots.
// Reassigning a slot must not let the old object's release clear its new value.
Counter *objc_storeWeak(Counter **slot,Counter *obj) {
    lab_lock(&refs_lock);
    for(unsigned i=0;i<16;i++) if(weak_slots[i]==slot) {
        weak_slots[i]=NULL;
        break;
    }
    register_weak(slot,obj);
    lab_unlock(&refs_lock);
    return obj;
}
void *objc_autoreleasePoolPush(void) {
    LabThread *t=pthread_self();
    CHECK(t->pools.depth<8);
    unsigned *mark=&t->pools.marks[t->pools.depth++];
    *mark=t->pools.used;
    return mark;
}
Counter *objc_autorelease(Counter *obj) {
    if(!obj || lab_immortal(obj)) return obj;
#ifdef LAB_TEARDOWN
    if(lab_class_has_dealloc(obj->isa) && !lab_retain_count(obj)) return obj;
#endif
    LabThread *t=pthread_self();
    CHECK(t->pools.depth && t->pools.used<32);
    t->pools.objects[t->pools.used++]=obj;
    return obj;
}
void objc_autoreleasePoolPop(void *token) {
    LabThread *t=pthread_self();
    CHECK(t->pools.depth && token==&t->pools.marks[t->pools.depth-1]);
    unsigned mark=t->pools.marks[t->pools.depth-1];
    while(t->pools.used>mark) {
        unsigned i=--t->pools.used;
        Counter *obj=t->pools.objects[i];
        t->pools.objects[i]=NULL;
        objc_release(obj);
    }
    t->pools.depth--;
}
#endif
