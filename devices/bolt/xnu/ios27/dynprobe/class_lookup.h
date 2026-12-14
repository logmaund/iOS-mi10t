#pragma once
// The ARM64 and ARM64e fixtures are compiled separately for their own ABI.
#if defined(__arm64e__)
#define CLASS_FIELD(tag) __ptrauth(2,1,tag)
#elif defined(BOLT_CLASS_LIBRARY) || defined(APPLE_MAINQUEUE)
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
