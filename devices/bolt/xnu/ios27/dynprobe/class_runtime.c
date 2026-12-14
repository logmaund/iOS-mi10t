// Project dylib. The ARM64 experiment adds an introspection root to the two test classes.
#include "init.h"
#include <ptrauth.h>

// The ARM64 and ARM64e fixtures are compiled separately for their own ABI.
#if defined(__arm64e__)
#define CLASS_FIELD(tag) __ptrauth(2,1,tag)
#elif defined(BOLT_CLASS_LIBRARY)
#define CLASS_FIELD(tag)
#else
#error Expected the ARM64e fixture or the ARM64 class library
#endif
typedef struct ClassRecord ClassRecord;
typedef struct { int32_t name,types,imp; } RelativeMethod;
typedef struct { uint32_t flags,count; RelativeMethod entries[]; } Methods;
typedef struct {
    uint64_t prefix[3];
    const char *name;
    const Methods * CLASS_FIELD(0xc310) methods;
} ReadOnly;
struct ClassRecord {
    ClassRecord * CLASS_FIELD(0x6ae1) isa;
    ClassRecord * CLASS_FIELD(0xb5ab) parent;
    uint64_t cache_address,cache_state;
    const ReadOnly * CLASS_FIELD(0x61f8) ro;
};
typedef struct { ClassRecord *receiver,*current; } Super;
typedef int (*Message)(ClassRecord *,const char *,int);
typedef void (*Load)(ClassRecord *,const char *);
unsigned long _objc_empty_cache[2];
static ClassRecord *root,*child;
static unsigned sequence,sends,super_calls,inherited;
extern int exercise_classes(void);

static void note(const char *s,unsigned length) {
    long fd=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    if(fd<0) return;
    syscall6(SYS_write,fd,(long)s,length,0,0,0);
    syscall6(SYS_close,fd,0,0,0,0,0);
}
#define STEP(s) note("DYN " s "\n",sizeof("DYN " s))
void note_load(unsigned step) {
    sequence=sequence*10+step;
#ifdef BOLT_CLASS_LIBRARY
    if(step==3) { STEP("NSObject +load"); return; }
#endif
    if(step==1) STEP("Root +load");
    else if(step==2) STEP("Child +load");
    else STEP("Child invalid state");
}

static int class_same(const char *a,const char *b) {
    while(*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}
static const void *relative(const int32_t *field) {
    return (const char *)field+*field;
}
static const char *selector(const RelativeMethod *m) {
    return *(const char *const *)relative(&m->name);
}
static const RelativeMethod *lookup(ClassRecord *meta,const char *cmd) {
    const Methods *methods=meta->ro->methods;
#ifdef BOLT_CLASS_LIBRARY
    enum { max_methods=4 };
#else
    enum { max_methods=3 };
#endif
    if(!methods || methods->flags!=0x8000000c || methods->count>max_methods) return 0;
    for(unsigned i=0;i<methods->count;i++) {
        const RelativeMethod *m=methods->entries+i;
        if(class_same(selector(m),cmd)) return m;
    }
    return 0;
}
static int invoke(const RelativeMethod *m,ClassRecord *receiver,const char *cmd,int arg) {
    if(!m || selector(m)!=cmd || !(class_same(cmd,"probe:") || class_same(cmd,"bias:"))) return -100;
    Message fn=(Message)ptrauth_sign_unauthenticated(relative(&m->imp),ptrauth_key_function_pointer,0);
    return fn(receiver,cmd,arg);
}

#ifdef TLS_TEST
#include "tls_runtime.h"
#elif defined(THREAD_TEST)
#include "thread_runtime.h"
#elif defined(OBJECT_TEST)
#include "object_runtime.h"
#endif

#ifdef BOLT_CLASS_LIBRARY
#include "../arm64-objc/identity.h"
// This fixture only uses general purpose registers. Return the full
// pointer width for object messages and the low 32 bits for int methods.
PUBLIC uintptr_t objc_msgSend(ClassRecord *receiver,const char *cmd,uintptr_t arg) {
    if(!receiver) { nil_sends++; return 0; }
    if(!class_same(cmd,"probe:") && !class_same(cmd,"bias:"))
        return identity_message(receiver,cmd,arg);
    if(receiver==base_class) return -100;
#else
int objc_msgSend(ClassRecord *receiver,const char *cmd,int arg) {
#endif
#ifdef OBJECT_TEST
    if(receiver!=root && receiver!=child) return send_instance(receiver,cmd,arg);
#else
    if(receiver!=root && receiver!=child) return -100;
#endif
    ++sends;
    const RelativeMethod *m=lookup(receiver->isa,cmd);
    if(!m && receiver==child) {
        ++inherited;
        m=lookup(receiver->isa->parent,cmd);
    }
    return invoke(m,receiver,cmd,arg);
}
int objc_msgSendSuper2(const Super *s,const char *cmd,int arg) {
#ifdef BOLT_CLASS_LIBRARY
    if(s->current==root && class_same(cmd,"dealloc")) {
        const RelativeMethod *m=lookup(base_class,cmd);
        if(!m || selector(m)!=cmd) { invalid++; return -100; }
        typedef void (*Destructor)(void *,const char *);
        ((Destructor)relative(&m->imp))(s->receiver,cmd);
        return 0;
    }
#endif
#ifdef OBJECT_TEST
    if(s->receiver!=child) return send_instance_super(s,cmd,arg);
#endif
    if(s->receiver!=child || s->current!=child->isa) return -100;
    ++super_calls;
    return invoke(lookup(s->current->parent,cmd),s->receiver,cmd,arg);
}

static unsigned loaded;
static int load_once(ClassRecord *cls) {
    unsigned bit=cls==root ? 1 : 2;
#ifdef BOLT_CLASS_LIBRARY
    if(cls==base_class) bit=4;
    if(cls==root && !load_once(base_class)) return 0;
#endif
    if(loaded&bit) return 1;
    if(cls==child && !load_once(cls->parent)) return 0;
    const RelativeMethod *m=lookup(cls->isa,"load");
    if(!m) return 0;
    Load fn=(Load)ptrauth_sign_unauthenticated(relative(&m->imp),ptrauth_key_function_pointer,0);
    fn(cls,selector(m));
    loaded|=bit;
    return 1;
}

#ifdef BOLT_CLASS_LIBRARY
static int register_classes(ClassRecord *const *classes,ClassRecord *const *nonlazy) {
    base_class=classes[0];
    if(base_class!=nonlazy[0] || base_class->parent || base_class->isa->isa!=base_class->isa ||
       base_class->isa->parent!=base_class || !class_same(base_class->ro->name,"NSObject") ||
       classes[1]->parent!=base_class || classes[1]->isa->parent!=base_class->isa ||
       classes[1]->isa->isa!=base_class->isa || classes[2]->isa->isa!=base_class->isa) return 132;
    classes++;
    nonlazy++;
    enum { expected_loads=312, expected_mask=7 };
#else
int run_probe(ClassRecord *const *classes,ClassRecord *const *nonlazy) {
    enum { expected_loads=12, expected_mask=3 };
#endif
    root=classes[0];
    child=classes[1];
    if(root!=nonlazy[0] || child!=nonlazy[1] ||
#ifndef BOLT_CLASS_LIBRARY
       root->parent ||
#endif
       child->parent!=root ||
       child->isa->parent!=root->isa || !class_same(root->ro->name,"BoltRoot") ||
       !class_same(child->ro->name,"BoltChild")) return 132;
#ifdef BOLT_CLASS_LIBRARY
    STEP("three classes registered");
#else
    STEP("two classes registered");
#endif
    // Ask for the child first, then revisit both. Each must run exactly once.
    if(!load_once(nonlazy[1]) || !load_once(nonlazy[0]) || !load_once(nonlazy[1]) ||
       sequence!=expected_loads || loaded!=expected_mask) return 133;
#ifdef BOLT_CLASS_LIBRARY
    return 0;
}

// The static linker supplies these section boundaries. The constructor sees
// the relocated lists before the application starts.
extern ClassRecord *const registered[] __asm("section$start$__DATA_CONST$__objc_classlist");
extern ClassRecord *const nonlazy_classes[] __asm("section$start$__DATA_CONST$__objc_nlclslist");
__attribute__((constructor)) static void class_init(void) {
    int error=register_classes(registered,nonlazy_classes);
    if(error) syscall6(SYS_exit,error,0,0,0,0,0);
}
__attribute__((visibility("default"))) int run_probe(int (*inspect)(void *,void *),
        ProbeRegister probe,AllocateInstance allocate,const void *cache) {
    if(loaded!=7 || sequence!=312 || !inspect) return 133;
    if(!probe || allocate!=class_createInstance || cache!=_objc_empty_cache ||
       cache!=(const void *)base_class->cache_address) return 135;
    call_register=probe;
    app_allocator=allocate;
    inspect_objects=inspect;
#endif
    int result=exercise_classes();
    if(sends!=3 || super_calls!=1 || inherited!=1 || (result!=5 && result!=7)) return 134;
    STEP("override super and inheritance");
#ifdef OBJECT_TEST
    return run_objects();
#else
    return result;
#endif
}
