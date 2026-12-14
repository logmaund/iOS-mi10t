// Only the checked project fixtures. The loader has no external inputs
// for method targets, dependencies or signing attributes.
typedef struct { unsigned size,crc; } ClassBuild;
typedef struct { unsigned site,target,tag; uint64_t raw; } ClassSlot;
#include "class_plan.h"

#define REBASE_FIELD(tag) case tag: { \
    typedef void * __ptrauth(2,1,tag) Field; \
    *(Field *)(base+slot->site)=base+slot->target; break; \
}

static int exercise_objc(Byte *app) {
    long fd=syscall6(SYS_open,(long)"/usr/lib/libObjProbe.dylib",0,0,0,0,0);
    if(fd<0) return 130;
    long size=syscall6(SEEK,fd,0,2,0,0,0);
    long addr=size>6*PAGE && size<7*PAGE ? syscall6(MAP,0,size,1,2,fd,0) : -1;
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(addr<=0) return 131;
    Byte *base=(Byte *)addr;
    unsigned crc=checksum(base,size),known=0;
    for(unsigned i=0;i<sizeof(class_builds)/sizeof(*class_builds);i++)
        if(class_builds[i].size==size && class_builds[i].crc==crc) known++;
    if(known!=1) return 131;
    for(unsigned i=0;i<sizeof(class_slots)/sizeof(*class_slots);i++) {
        const ClassSlot *slot=class_slots+i;
        if(*(const uint64_t *)(base+slot->site)!=slot->raw) return 131;
    }
    if(syscall6(PROTECT,addr+2*PAGE,4*PAGE,3,0,0,0)) return 135;
    for(unsigned i=0;i<sizeof(class_slots)/sizeof(*class_slots);i++) {
        const ClassSlot *slot=class_slots+i;
#if defined(TLS_TEST) || defined(CLEANUP_TEST)
        if(slot->site==0x100a0
#ifdef CLEANUP_TEST
           || slot->site==0x100b8 || slot->site==0x100d0 || slot->site==0x100e8
#endif
        ) {
            // Only the compiler-generated descriptors in this fixture.
            if(slot->target!=TLS_ENTRY || slot->tag) return 131;
            typedef void *(*Resolver)(const unsigned char *);
            *(Resolver *)(base+slot->site)=(Resolver)ptrauth_sign_unauthenticated(
                base+TLS_ENTRY,ptrauth_key_function_pointer,0);
            continue;
        }
#endif
        switch(slot->tag) {
            case 0: *(void **)(base+slot->site)=base+slot->target; break;
            REBASE_FIELD(0x6ae1)
            REBASE_FIELD(0xb5ab)
            REBASE_FIELD(0x61f8)
            REBASE_FIELD(0xc310)
            default: return 131;
        }
    }
    if(syscall6(PROTECT,addr+2*PAGE,3*PAGE,1,0,0,0) ||
       syscall6(PROTECT,addr+PAGE,PAGE,5,0,0,0)) return 135;
#ifdef CLEANUP_TEST
    REPORT("DYN 46 cleanup rebases");
#elif defined(TLS_TEST)
    REPORT("DYN 43 TLS rebases");
#elif defined(THREAD_TEST)
    REPORT("DYN 42 thread rebases");
#elif defined(POOL_TEST)
    REPORT("DYN 42 pool rebases");
#elif defined(OBJECT_TEST)
    REPORT("DYN 41 object rebases");
#else
    REPORT("DYN 31 class rebases");
#endif
    typedef struct ClassRecord ClassRecord;
    typedef int (*Run)(ClassRecord *const *,ClassRecord *const *);
    Run run=(Run)ptrauth_sign_unauthenticated(base+CLASS_ENTRY,ptrauth_key_function_pointer,0);
    int result=run((ClassRecord **)(base+2*PAGE),(ClassRecord **)(base+2*PAGE+16));
    if(result!=5 && result!=7) return result>=100 ? result : 136;
    *(volatile unsigned *)(app+RECEIPT_OFFSET)=result;
    return 0;
}
#undef REBASE_FIELD
