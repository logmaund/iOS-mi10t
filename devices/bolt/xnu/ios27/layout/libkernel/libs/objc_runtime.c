// Closed class hierarchy for the cumulative interpreter. Initialize all
// pointers at runtime because neither interpreter can rebase itself.
#include "objc_runtime.h"
#include "byte_strings.h"
#include "system_lab.h"

ClassRecord lab_root,lab_meta;
uintptr_t _objc_empty_cache[2];
static ClassRecord probe,probe_meta,child,child_meta;
#ifdef LAB_TAGGED
#include "tagged.h"
static ClassRecord immediate,immediate_meta;
#ifdef LAB_DEFAULTS
static ClassRecord local_provider,local_meta,misc_provider,misc_meta;
#ifdef LAB_USERS
static ClassRecord manager,manager_meta;
#ifdef LAB_VERSION
static ClassRecord boot_provider,boot_meta;
#ifdef LAB_PREFERENCES
#ifdef LAB_TEARDOWN
#ifdef LAB_WEAK_TABLE
#ifdef LAB_AUTO_INIT
#ifdef LAB_CONTROLLER_LIFETIME
enum { records=40, weak_capacity=8 };
static ClassRecord ui_test,ui_meta;
#else
enum { records=38, weak_capacity=8 };
#endif
static ClassRecord startup[2],startup_meta[2];
#else
enum { records=34, weak_capacity=8 };
#endif
ClassRecord lab_weak_class;
static ClassRecord weak_meta,weak_key,key_meta;
typedef struct {
    Counter header;
    unsigned initialized;
    Counter *slots[weak_capacity];
} WeakTable;
#else
enum { records=30 };
#endif
static ClassRecord lifetime[3],lifetime_meta[3];
#else
enum { records=24 };
#endif
static ClassRecord providers[4],provider_meta[4];
#else
enum { records=16 };
#endif
#else
enum { records=14 };
#endif
#else
enum { records=12 };
#endif
#else
enum { records=8 };
#endif
#else
enum { records=6 };
#endif
static ReadOnly info[records];
static union { Methods list; unsigned char bytes[sizeof(Methods)+3*sizeof(RelativeMethod)]; } lists[records];
static const char *names[records][3];
static LabUnfair selector_lock;
static char selectors[32][64];
static unsigned used;
typedef struct { Counter header; uintptr_t total; } Accumulator;

const char *sel_registerName(const char *name) {
    if(!name) return NULL;
    size_t length=strnlen(name,sizeof(selectors[0]));
    if(length==sizeof(selectors[0])) return NULL;
    os_unfair_lock_lock(&selector_lock);
    unsigned i=0;
    while(i<used && strcmp(selectors[i],name)) i++;
    if(i==used && i<32) memcpy(selectors[used++],name,length+1);
    os_unfair_lock_unlock(&selector_lock);
    return i<32?selectors[i]:NULL;
}
const char *sel_getUid(const char *name) { return sel_registerName(name); }
const char *sel_getName(const char *cmd) { return cmd?cmd:"<null selector>"; }

static bool registered(const void *p) {
#ifdef LAB_DEFAULTS
#ifdef LAB_USERS
#ifdef LAB_VERSION
#ifdef LAB_PREFERENCES
    for(unsigned i=0;i<4;i++) if(p==providers+i) return true;
#endif
    if(p==&boot_provider) return true;
#endif
    if(p==&manager) return true;
#endif
    if(p==&local_provider || p==&misc_provider) return true;
#endif
#ifdef LAB_TAGGED
    if(p==&immediate) return true;
#endif
#ifdef LAB_TEARDOWN
#ifdef LAB_WEAK_TABLE
#ifdef LAB_AUTO_INIT
#ifdef LAB_CONTROLLER_LIFETIME
    if(p==&ui_test) return true;
#endif
    if(p==startup || p==startup+1) return true;
#endif
    if(p==&lab_weak_class || p==&weak_key) return true;
#endif
    for(unsigned i=0;i<3;i++) if(p==lifetime+i) return true;
#endif
    return p==&lab_root || p==&probe || p==&child;
}
bool class_isMetaClass(ClassRecord *cls) {
#ifdef LAB_LOOKUP
    if(lab_proxy_key(cls)) return lab_proxy_key(cls)&1;
#endif
#ifdef LAB_TAGGED
    if(cls==&immediate_meta) return true;
#endif
#ifdef LAB_DEFAULTS
#ifdef LAB_USERS
#ifdef LAB_VERSION
#ifdef LAB_PREFERENCES
    for(unsigned i=0;i<4;i++) if(cls==provider_meta+i) return true;
#endif
    if(cls==&boot_meta) return true;
#endif
    if(cls==&manager_meta) return true;
#endif
    if(cls==&local_meta || cls==&misc_meta) return true;
#endif
#ifdef LAB_TEARDOWN
#ifdef LAB_WEAK_TABLE
#ifdef LAB_AUTO_INIT
#ifdef LAB_CONTROLLER_LIFETIME
    if(cls==&ui_meta) return true;
#endif
    if(cls==startup_meta || cls==startup_meta+1) return true;
#endif
    if(cls==&weak_meta || cls==&key_meta) return true;
#endif
    for(unsigned i=0;i<3;i++) if(cls==lifetime_meta+i) return true;
#endif
    return cls==&lab_meta || cls==&probe_meta || cls==&child_meta;
}
bool lab_class_record(const void *p) {
#ifdef LAB_LOOKUP
    if(lab_proxy_key(p)) return false;
#endif
    return registered(p) || class_isMetaClass((ClassRecord *)p);
}
ClassRecord *objc_lookUpClass(const char *name) {
#ifdef LAB_TAGGED
    if(name && !strcmp(name,"LabImmediate")) return &immediate;
#endif
#ifdef LAB_DEFAULTS
#ifdef LAB_USERS
#ifdef LAB_VERSION
#ifdef LAB_PREFERENCES
    if(name) for(unsigned i=0;i<4;i++)
        if(providers[i].ro && !strcmp(name,providers[i].ro->name)) return providers+i;
#endif
    if(name && boot_provider.ro && !strcmp(name,boot_provider.ro->name)) return &boot_provider;
#endif
    if(name && manager.ro && !strcmp(name,manager.ro->name)) return &manager;
#endif
    if(name && local_provider.ro && !strcmp(name,local_provider.ro->name)) return &local_provider;
    if(name && misc_provider.ro && !strcmp(name,misc_provider.ro->name)) return &misc_provider;
#endif
#ifdef LAB_TEARDOWN
#ifdef LAB_WEAK_TABLE
#ifdef LAB_AUTO_INIT
#ifdef LAB_CONTROLLER_LIFETIME
    if(name && !strcmp(name,"LabUIFinalizer")) return &ui_test;
#endif
    for(unsigned i=0;i<2;i++) if(name && startup[i].ro && !strcmp(name,startup[i].ro->name)) return startup+i;
#endif
    if(name && !strcmp(name,"NSConcreteHashTable")) return &lab_weak_class;
    if(name && !strcmp(name,"LabWeakKey")) return &weak_key;
#endif
    if(name) for(unsigned i=0;i<3;i++)
        if(lifetime[i].ro && !strcmp(name,lifetime[i].ro->name)) return lifetime+i;
#endif
    if(name) for(ClassRecord *c=&child;c;c=c->parent)
        if(!strcmp(c->ro->name,name)) return c;
    return NULL;
}
ClassRecord *objc_getClass(const char *name) { return objc_lookUpClass(name); }
ClassRecord *object_getClass(const void *obj) {
    if(!obj) return NULL;
#ifdef LAB_LOOKUP
    if(lab_proxy_key(obj)) return ((const ClassRecord *)obj)->isa;
#endif
#ifdef LAB_TAGGED
    if(lab_is_tagged(obj)) return lab_tag_class(obj);
#endif
    if(lab_class_record(obj)) return ((const ClassRecord *)obj)->isa;
    return ((const Counter *)obj)->isa;
}
const char *class_getName(ClassRecord *c) {
#ifdef LAB_LOOKUP
    if(lab_proxy_key(c)) return lab_table_name(lab_proxy_key(c));
#endif
    return lab_class_record(c)?c->ro->name:"";
}
const char *object_getClassName(const void *obj) { return class_getName(object_getClass(obj)); }
ClassRecord *class_getSuperclass(ClassRecord *c) {
#ifdef LAB_LOOKUP
    if(lab_proxy_key(c)) return c->parent;
#endif
    return lab_class_record(c)?c->parent:NULL;
}
ClassRecord *objc_opt_class(void *obj) {
#ifdef LAB_LOOKUP
    if(lab_proxy_key(obj)) return obj;
#endif
    return lab_class_record(obj)?obj:object_getClass(obj);
}
void *objc_opt_self(void *obj) { return obj; }
bool objc_opt_isKindOfClass(void *obj,ClassRecord *target) {
    for(ClassRecord *c=object_getClass(obj);c;c=class_getSuperclass(c))
        if(c==target) return true;
    return false;
}
size_t class_getInstanceSize(ClassRecord *cls) {
    if(class_isMetaClass(cls)) return sizeof(ClassRecord);
#ifdef LAB_INSTANCES
    if(lab_proxy_key(cls)) return (lab_instance_bytes(lab_proxy_key(cls))+7u)&~7u;
#endif
#ifdef LAB_DEFAULTS
#ifdef LAB_USERS
#ifdef LAB_VERSION
#ifdef LAB_PREFERENCES
    for(unsigned i=0;i<4;i++) if(cls==providers+i) return i?48:104;
#endif
    if(cls==&boot_provider) return 48;
#endif
    if(cls==&manager) return 40;
#endif
    if(cls==&local_provider) return 376;
    if(cls==&misc_provider) return 48;
#endif
#ifdef LAB_WEAK_TABLE
#ifdef LAB_CONTROLLER_LIFETIME
    if(cls==&ui_test) return 392;
#endif
    if(cls==&lab_weak_class) return sizeof(WeakTable);
#endif
    if(!registered(cls)) return 0;
    return cls==&lab_root?sizeof(Counter):sizeof(Accumulator);
}
void *object_getIndexedIvars(Counter *obj) {
#ifdef LAB_TAGGED
    if(lab_is_tagged(obj)) return NULL;
#endif
    return obj?(unsigned char *)obj+class_getInstanceSize(object_getClass(obj)):NULL;
}
Counter *class_createInstance(ClassRecord *cls,size_t extra) {
#ifdef LAB_INSTANCES
    if(lab_proxy_key(cls)) return lab_instance_alloc(cls,extra);
#endif
    size_t bytes;
#ifdef LAB_TAGGED
    if(cls==&immediate) return NULL;
#endif
    if(!registered(cls) || __builtin_add_overflow(class_getInstanceSize(cls),extra,&bytes))
        return NULL;
#ifdef LAB_AUTO_INIT
    if(!lab_prepare_class(cls)) return NULL;
#endif
    Counter *obj=malloc_type_calloc(1,bytes,0x4f424a430001ull);
    if(obj) { obj->isa=cls; obj->refs=1; }
    return obj;
}
Counter *objc_alloc(ClassRecord *cls) { return class_createInstance(cls,0); }
void lab_dispose(Counter *obj) {
#ifdef LAB_INSTANCES
    if(lab_proxy_key(obj->isa)) { lab_instance_free(obj); return; }
#endif
    if(!registered(obj->isa) || obj->refs) __builtin_trap();
    free(obj);
}

const RelativeMethod *class_getInstanceMethod(ClassRecord *cls,const char *cmd) {
    if(!cmd) return NULL;
    for(;lab_class_record(cls);cls=cls->parent) {
        const RelativeMethod *m=lookup(cls,cmd);
        if(m) return m;
    }
    return NULL;
}
bool class_respondsToSelector(ClassRecord *cls,const char *cmd) {
#ifdef LAB_LOOKUP
    if(lab_proxy_key(cls)) return lab_proxy_bound(cls,cmd);
#endif
    return class_getInstanceMethod(cls,cmd)!=NULL;
}
bool objc_opt_respondsToSelector(void *obj,const char *cmd) {
    return class_respondsToSelector(object_getClass(obj),cmd);
}
static WordMethod implementation(const RelativeMethod *m) {
    if(!m) return NULL;
    return (WordMethod)ptrauth_sign_unauthenticated(relative(&m->imp),ptrauth_key_function_pointer,0);
}
WordMethod class_getMethodImplementation(ClassRecord *cls,const char *cmd) {
    return implementation(class_getInstanceMethod(cls,cmd));
}
WordMethod object_getMethodImplementation(void *obj,const char *cmd) {
    return class_getMethodImplementation(object_getClass(obj),cmd);
}

// This fixture uses x0 through x2 and returns one machine word. Invoke the
// canonical selector from the method record even for a string lookup.
static uintptr_t send(void *obj,ClassRecord *start,const char *cmd,uintptr_t arg) {
#ifdef LAB_LOOKUP
    if(obj && lab_proxy_key(start)) {
        uintptr_t result;
        if(lab_proxy_send(obj,start,cmd,arg,&result)!=LAB_BOUND) __builtin_trap();
        return result;
    }
#endif
    if(!obj) return 0;
    const RelativeMethod *m=class_getInstanceMethod(start,cmd);
    if(!m) __builtin_trap();
    return implementation(m)(obj,selector(m),arg);
}
uintptr_t objc_msgSend(void *obj,const char *cmd,uintptr_t arg) {
    return send(obj,object_getClass(obj),cmd,arg);
}
uintptr_t objc_msgSendSuper2(const Super *s,const char *cmd,uintptr_t arg) {
    return send(s->receiver,class_getSuperclass(s->current),cmd,arg);
}
Counter *objc_alloc_init(ClassRecord *cls) {
#ifdef LAB_IVARS
    if(lab_proxy_key(cls) && !lab_instance_eligible(cls)) return NULL;
#endif
    return (Counter *)objc_msgSend(objc_alloc(cls),"init",0);
}
Counter *objc_opt_new(ClassRecord *cls) {
#ifdef LAB_INSTANCES
    if(lab_proxy_key(cls) && !lab_instance_eligible(cls)) return NULL;
#endif
    return (Counter *)objc_msgSend(cls,"new",0);
}

static uintptr_t new_object(void *cls,const char *cmd,uintptr_t arg) {
    return (uintptr_t)objc_alloc_init(cls);
}
static uintptr_t identity(void *obj,const char *cmd,uintptr_t arg) {
    return (uintptr_t)obj;
}
static uintptr_t initialize(void *obj,const char *cmd,uintptr_t arg) {
    ((Accumulator *)obj)->total=1;
    return (uintptr_t)obj;
}
static uintptr_t total(void *obj,const char *cmd,uintptr_t arg) {
    return ((Accumulator *)obj)->total;
}
static uintptr_t advance(void *obj,const char *cmd,uintptr_t arg) {
    return ((Accumulator *)obj)->total+=arg;
}
static uintptr_t twice(void *obj,const char *cmd,uintptr_t arg) {
    Super s={obj,&child};
    return objc_msgSendSuper2(&s,cmd,2*arg);
}

static void record(unsigned index,ClassRecord *cls,ClassRecord *isa,ClassRecord *parent,
                   const char *name) {
    cls->isa=isa;
    cls->parent=parent;
    cls->cache_address=(uintptr_t)_objc_empty_cache;
    info[index].name=name;
    info[index].methods=&lists[index].list;
    cls->ro=&info[index];
}
static void offset(int32_t *field,const void *address) {
    intptr_t delta=(intptr_t)address-(intptr_t)field;
    if(!delta || (int32_t)delta!=delta) __builtin_trap();
    *field=(int32_t)delta;
}
static void method(unsigned index,const char *name,const char *type,WordMethod fn) {
    Methods *list=&lists[index].list;
    unsigned slot=list->count;
    if(slot>=3) __builtin_trap();
    names[index][slot]=sel_registerName(name);
    if(!names[index][slot]) __builtin_trap();
    list->flags=0x8000000c;
    RelativeMethod *m=&list->entries[list->count++];
    offset(&m->name,&names[index][slot]);
    offset(&m->types,type);
    offset(&m->imp,ptrauth_strip(fn,ptrauth_key_function_pointer));
}
#ifdef LAB_TAGGED
static uintptr_t tagged_value(void *obj,const char *cmd,uintptr_t arg) {
    unsigned tag;
    uintptr_t value;
    intptr_t signed_value;
    if(!lab_decode_tag(obj,&tag,&value,&signed_value)) __builtin_trap();
    return value;
}
#endif
#ifdef LAB_DEFAULTS
// Focused provider models. Only the lazy reference slot is accessed as
// cache storage. NSObject supplies the lab's minimal lifetime behavior.
void lab_register_defaults(WordMethod misc,WordMethod value) {
#ifdef LAB_PREFERENCES
    const char *classes[]={"SBExternalDefaults","SBThermalDefaults","SBSecurityDefaults","SBExternalWifiDefaults"};
    for(unsigned i=0;i<4;i++) {
        record(16+i*2,providers+i,provider_meta+i,&lab_root,classes[i]);
        record(17+i*2,provider_meta+i,&lab_meta,&lab_meta,classes[i]);
    }
#endif
    record(8,&local_provider,&local_meta,&lab_root,"SBLocalDefaults");
    record(9,&local_meta,&lab_meta,&lab_meta,"SBLocalDefaults");
    record(10,&misc_provider,&misc_meta,&lab_root,"SBMiscellaneousDefaults");
    record(11,&misc_meta,&lab_meta,&lab_meta,"SBMiscellaneousDefaults");
    method(8,"miscellaneousDefaults","@16@0:8",misc);
    method(10,"enableDynamicJetsamLimits","B16@0:8",value);
}
#endif
#ifdef LAB_USERS
void lab_register_user(WordMethod shared,WordMethod init,WordMethod multi) {
    record(12,&manager,&manager_meta,&lab_root,"UMUserManager");
    record(13,&manager_meta,&lab_meta,&lab_meta,"UMUserManager");
    method(13,"sharedManager","@16@0:8",shared);
    method(12,"init","@16@0:8",init);
    method(12,"isMultiUser","B16@0:8",multi);
}
#endif
#ifdef LAB_VERSION
void lab_register_boot(WordMethod getter,WordMethod read) {
    record(14,&boot_provider,&boot_meta,&lab_root,"SBBootDefaults");
    record(15,&boot_meta,&lab_meta,&lab_meta,"SBBootDefaults");
    method(8,"bootDefaults","@16@0:8",getter);
    method(14,"lastSystemBuildVersion","@16@0:8",read);
    method(14,"lastRestoreIdentifier","@16@0:8",read);
}
#endif
#ifdef LAB_TEARDOWN
#ifdef LAB_AUTO_INIT
#ifdef LAB_CONTROLLER_LIFETIME
#include "controller_lifetime.h"
#endif
#include "auto_init.h"
#endif
#include "teardown.h"
#ifdef LAB_WEAK_TABLE
#include "weak_table.h"
#endif
#endif
void lab_classes_init(void) {
    record(0,&lab_root,&lab_meta,NULL,"NSObject");
    record(1,&lab_meta,&lab_meta,&lab_root,"NSObject");
    record(2,&probe,&probe_meta,&lab_root,"LabAccumulator");
    record(3,&probe_meta,&lab_meta,&lab_meta,"LabAccumulator");
    record(4,&child,&child_meta,&probe,"LabDouble");
    record(5,&child_meta,&lab_meta,&probe_meta,"LabDouble");
    method(0,"init","@16@0:8",identity);
    method(1,"new","@16@0:8",new_object);
    method(2,"init","@16@0:8",initialize);
    method(2,"advance:","Q24@0:8Q16",advance);
    method(2,"total","Q16@0:8",total);
    method(4,"advance:","Q24@0:8Q16",twice);
#ifdef LAB_TEARDOWN
#ifdef LAB_AUTO_INIT
#ifdef LAB_CONTROLLER_LIFETIME
    ui_lifetime_classes();
#endif
    startup_classes();
#endif
    lifetime_classes();
#ifdef LAB_WEAK_TABLE
    weak_classes();
#endif
#endif
#ifdef LAB_TAGGED
    record(6,&immediate,&immediate_meta,&lab_root,"LabImmediate");
    record(7,&immediate_meta,&lab_meta,&lab_meta,"LabImmediate");
    method(6,"total","Q16@0:8",tagged_value);
#endif
}
