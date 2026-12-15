// The instance bytes belong to the receiver. Keep the project's reference
// counter and initialized state in a separate, bounded ownership table.
#include "objc_runtime.h"
#include "byte_strings.h"
#include "system_lab.h"

enum { capacity=32 };
typedef struct { Counter *object; unsigned refs; bool initialized,reject_init; } Entry;
static Entry live[capacity];
static LabUnfair object_lock;
static unsigned used;
#ifndef LAB_AUTO_INIT
static unsigned serial,order[3501];
#endif

enum Op { Unsupported, Initialize, Alloc, Zone, New, Init, Retain, Release,
          Autorelease, Count, Hash, Equal, Member, IsProxy };
static enum Op operation(const LabMethod *m) {
    if(strcmp(m->owner,"NSObject") || strcmp(m->source,"/usr/lib/libobjc.A.dylib"))
        return Unsupported;
    const char *s=m->selector,*t=m->types;
    if(m->key&1) {
        if(!strcmp(s,"initialize") && !strcmp(t,"v16@0:8")) return Initialize;
        if(!strcmp(s,"alloc") && !strcmp(t,"@16@0:8")) return Alloc;
        if(!strcmp(s,"allocWithZone:") && !strcmp(t,"@24@0:8^{_NSZone=}16")) return Zone;
        if(!strcmp(s,"new") && !strcmp(t,"@16@0:8")) return New;
    } else {
        if(!strcmp(s,"init") && !strcmp(t,"@16@0:8")) return Init;
        if(!strcmp(s,"retain") && !strcmp(t,"@16@0:8")) return Retain;
        if(!strcmp(s,"release") && !strcmp(t,"Vv16@0:8")) return Release;
        if(!strcmp(s,"autorelease") && !strcmp(t,"@16@0:8")) return Autorelease;
        if(!strcmp(s,"retainCount") && !strcmp(t,"Q16@0:8")) return Count;
        if(!strcmp(s,"hash") && !strcmp(t,"Q16@0:8")) return Hash;
        if(!strcmp(s,"isEqual:") && !strcmp(t,"B24@0:8@16")) return Equal;
        if(!strcmp(s,"isMemberOfClass:") && !strcmp(t,"B24@0:8#16")) return Member;
        if(!strcmp(s,"isProxy") && !strcmp(t,"B16@0:8")) return IsProxy;
    }
    return Unsupported;
}
static bool matches(uint32_t k,const char *name,enum Op expected) {
    LabMethod m;
    return lab_table_find(k,name,&m) && operation(&m)==expected;
}
static bool eligible(ClassRecord *cls,bool designated) {
    uint32_t k=lab_proxy_key(cls);
    if(!k || (k&1) || lab_instance_bytes(k)<sizeof(void *)) return false;
    for(uint32_t ancestor=k;ancestor;ancestor=lab_table_parent(ancestor))
        if(!matches(ancestor+1,"initialize",Initialize)
#ifdef LAB_AUTO_INIT
           && !lab_init_order(lab_proxy_class(lab_table_name(ancestor)))
#endif
           ) return false;
    bool init=matches(k,"init",Init);
#ifdef LAB_IVARS
    if(designated && !init) init=lab_designated(k);
#else
    (void)designated;
#endif
    return matches(k+1,"alloc",Alloc) && matches(k+1,"new",New) &&
           init && matches(k,"retain",Retain) &&
           matches(k,"release",Release) && matches(k,"autorelease",Autorelease);
}
bool lab_instance_eligible(ClassRecord *cls) { return eligible(cls,false); }
#ifdef LAB_DEFAULTS
extern bool lab_defaults_bound(const LabMethod *);
extern int lab_defaults_send(void *,const LabMethod *,uintptr_t *);
#endif
bool lab_instance_bound(ClassRecord *start,const LabMethod *m) {
#ifdef LAB_DEFAULTS
    if(lab_defaults_bound(m)) return true;
#endif
#ifdef LAB_IVARS
#ifdef LAB_PROPERTIES
    if(lab_property_bound(m)) return true;
#endif
    if(lab_field_bound(m)) return true;
#endif
    enum Op op=operation(m);
    uint32_t k=lab_proxy_key(start);
    if(op==Unsupported || op==Initialize || !k || ((k^m->key)&1)) return false;
    return eligible(k&1?lab_proxy_class(lab_table_name(k)):start,op!=New);
}

#ifndef LAB_AUTO_INIT
// Only the inherited NSObject class initializer is modeled. No user
// callbacks can run inside this lock. Ancestors transition first.
static void prepare_locked(uint32_t k) {
    if(!k || order[k/2]) return;
    prepare_locked(lab_table_parent(k));
    order[k/2]=++serial;
}
unsigned lab_init_order(ClassRecord *cls) {
    os_unfair_lock_lock(&object_lock);
    unsigned n=order[lab_proxy_key(cls)/2];
    os_unfair_lock_unlock(&object_lock);
    return n;
}
#endif
static Entry *entry_locked(Counter *obj) {
    if(obj) for(unsigned i=0;i<capacity;i++) if(live[i].object==obj) return live+i;
    return NULL;
}
unsigned lab_live_instances(void) {
    os_unfair_lock_lock(&object_lock);
    unsigned n=used;
    os_unfair_lock_unlock(&object_lock);
    return n;
}
unsigned *lab_instance_refs(Counter *obj) {
    os_unfair_lock_lock(&object_lock);
    Entry *e=entry_locked(obj);
    os_unfair_lock_unlock(&object_lock);
    // The owning reference or refs_lock keeps the slot live.
    return e?&e->refs:NULL;
}
bool lab_initialized(Counter *obj) {
    os_unfair_lock_lock(&object_lock);
    Entry *e=entry_locked(obj);
    bool ready=e && e->initialized;
    os_unfair_lock_unlock(&object_lock);
    return ready;
}
#ifdef LAB_CONSTRUCT
// Count only exits taken at the missing terminal method guard, before
// allocating storage. No method is invoked by this lookup.
static unsigned refused_dealloc;
unsigned lab_controller_preflight(void) {
    os_unfair_lock_lock(&object_lock);
    unsigned count=refused_dealloc;
    os_unfair_lock_unlock(&object_lock);
    return count;
}
#endif
Counter *lab_instance_alloc(ClassRecord *cls,size_t extra) {
    size_t bytes;
    if(__builtin_add_overflow(class_getInstanceSize(cls),extra,&bytes) ||
       bytes>1024*1024) return NULL;
#ifdef LAB_AUTO_INIT
    if(!lab_prepare_class(cls)) return NULL;
    // Never hand out a receiver that cannot take its last release.
    if(lab_class_has_dealloc(cls)) {
        if(!lab_proxy_bound(cls,"_objc_initiateDealloc")) return NULL;
#ifdef LAB_CONTROLLER_LIFETIME
        // The initiation adapter ends in a dynamic send, never a direct free.
        if(!lab_proxy_bound(cls,"dealloc")) {
#ifdef LAB_CONSTRUCT
            os_unfair_lock_lock(&object_lock);
            refused_dealloc++;
            os_unfair_lock_unlock(&object_lock);
#endif
            return NULL;
        }
#endif
    }
#endif
    if(!eligible(cls,true)) return NULL;
    // Reserve at least a complete Counter even for the 8-byte root.
    Counter *obj=malloc_type_calloc(1,bytes<sizeof(Counter)?sizeof(Counter):bytes,0x50524f5859ull);
    if(!obj) return NULL;
    obj->isa=cls;
    os_unfair_lock_lock(&object_lock);
    for(unsigned i=0;i<capacity;i++) if(!live[i].object) {
#ifndef LAB_AUTO_INIT
        prepare_locked(lab_proxy_key(cls));
#endif
        live[i]=(Entry){obj,1,false,false};
        used++;
        os_unfair_lock_unlock(&object_lock);
        return obj;
    }
    os_unfair_lock_unlock(&object_lock);
    free(obj);
    return NULL;
}
void lab_instance_free(Counter *obj) {
    os_unfair_lock_lock(&object_lock);
    Entry *e=entry_locked(obj);
    if(!e || e->refs || !used) __builtin_trap();
    *e=(Entry){0};
    used--;
    os_unfair_lock_unlock(&object_lock);
#ifdef LAB_IVARS
    lab_drop_fields(obj);
#endif
    free(obj);
}

// A per-object failure fixture exercises the consuming nil-initializer path.
bool lab_reject_init(Counter *obj) {
    os_unfair_lock_lock(&object_lock);
    Entry *e=entry_locked(obj);
    bool ok=e && !e->initialized;
    if(ok) e->reject_init=true;
    os_unfair_lock_unlock(&object_lock);
    return ok;
}

int lab_instance_send(void *obj,ClassRecord *actual,const LabMethod *m,uintptr_t arg,uintptr_t *out) {
#ifdef LAB_IVARS
#ifdef LAB_PROPERTIES
#ifdef LAB_DEFAULTS
    if(lab_defaults_bound(m)) return lab_defaults_send(obj,m,out);
#endif
    if(lab_property_bound(m)) return lab_property_send(obj,m,arg,out);
#endif
    if(lab_field_bound(m)) return lab_field_send(obj,m,arg,out);
#endif
    enum Op op=operation(m);
    if(op==Unsupported || op==Initialize || ((lab_proxy_key(actual)^m->key)&1))
        return LAB_METADATA;
    if(m->key&1) {
        if(!eligible(obj,op!=New)) return LAB_METADATA;
        if(op==Zone && arg) return LAB_METADATA;
        *out=(uintptr_t)(op==New?objc_alloc_init(obj):objc_alloc(obj));
        return LAB_BOUND;
    }
    if(!lab_instance_refs(obj)) return LAB_METADATA;
    switch(op) {
    case Init:
        os_unfair_lock_lock(&object_lock);
        Entry *e=entry_locked(obj);
        bool failed=e->reject_init;
        e->initialized=!failed;
        os_unfair_lock_unlock(&object_lock);
        if(failed) objc_release(obj);
        else *out=(uintptr_t)obj;
        break;
    case Retain: *out=(uintptr_t)objc_retain(obj); break;
    case Release: objc_release(obj); break;
    case Autorelease: *out=(uintptr_t)objc_autorelease(obj); break;
    case Count: *out=lab_retain_count(obj); break;
    case Hash: *out=(uintptr_t)obj>>3; break;
    case Equal: *out=(uintptr_t)obj==arg; break;
    case Member: *out=(uintptr_t)actual==arg; break;
    case IsProxy: *out=0; break;
    default: return LAB_METADATA;
    }
    return LAB_BOUND;
}
