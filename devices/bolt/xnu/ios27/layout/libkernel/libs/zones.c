// Private, fixed two-zone registry. Callers serialize all zone operations.
// Compile the unmodified malloc.c dispatch functions against the SDK zone ABI.
#include "init.h"
#include <stdbool.h>
#include <sys/param.h>
#include "library_api.h"
#include <malloc/malloc.h>

static __attribute__((noreturn)) void bad_zone(int line) {
    say("LIBKERNEL zone failure "); say_number(line); say("\n");
    syscall6(SYS_exit,238,0,0,0,0,0);
    __builtin_unreachable();
}
#define CHECK(x) do { if(!(x)) bad_zone(__LINE__); } while(0)
static malloc_zone_t early,pages;
static malloc_zone_t *registry[2];
static malloc_zone_t *_find_registered_zone(const void *,size_t *,bool);
static unsigned live[2];
enum { limit=65536, page=16384, slots=8 };
static struct { void *ptr; size_t size,mapped; } regions[slots];

#define MALLOC_NOINLINE __attribute__((noinline))
#define MALLOC_TARGET_64BIT 1
#define os_unlikely(x) __builtin_expect(!!(x),0)
#define MALLOC_TRACE(...) ((void)0)
#define MALLOC_TYPE_DESCRIPTOR_NONE ((malloc_type_descriptor_t){0})
#define malloc_callsite_fallback_type_descriptor() ((malloc_type_descriptor_t){1})
#define malloc_callsite_fallback_type_id() 1
#define malloc_get_tsd_type_id() (pthread_self()->zone_type)
#define malloc_set_tsd_type_descriptor(d) (pthread_self()->zone_type=(d).type_id)
#define default_zone (&early)
#define malloc_zones registry
#define lite_zone NULL
#define malloc_absolute_max_size limit
#define malloc_check_start 0
#define malloc_slowpath 0
#define malloc_simple_stack_logging 0
#define _malloc_has_logger() 0
#define _malloc_logger_get() NULL
#define _malloc_zone_malloc_instrumented_or_legacy(...) (bad_zone(__LINE__),NULL)
#define _malloc_zone_calloc_instrumented_or_legacy(...) (bad_zone(__LINE__),NULL)
#define malloc_set_errno_fast(opt,err) ((void)0)
#define malloc_report(...) bad_zone(__LINE__)
#define internal_check() bad_zone(__LINE__)
typedef unsigned malloc_zone_options_t;
typedef struct { uint64_t type_id; } malloc_type_descriptor_t;
typedef void malloc_logger_t(unsigned,uintptr_t,uintptr_t,uintptr_t,uintptr_t,unsigned);
enum { MZ_NONE=0, MALLOC_LOG_TYPE_ALLOCATE=2, MALLOC_LOG_TYPE_DEALLOCATE=4, MALLOC_LOG_TYPE_HAS_ZONE=8 };
#include "malloc.c.inc"

static unsigned index_of(malloc_zone_t *z) {
    CHECK(z==&early || z==&pages);
    return z==&pages;
}
static void *take(malloc_zone_t *z,size_t n) {
    unsigned i=index_of(z);
    void *p=NULL;
    if(!i) p=mfm_alloc(n);
    else if(n<=limit) {
        size_t bytes=(n ? n+page-1 : page)&~(size_t)(page-1);
        for(unsigned k=0;k<slots;k++) if(!regions[k].ptr) {
            long addr=syscall6(197,0,bytes,3,0x1002,-1,0);
            if(addr>0) {
                p=(void *)addr;
                regions[k]=(typeof(regions[k])){p,n ? n : 1,bytes};
            }
            break;
        }
    }
    if(p) live[i]++;
    else *(int *)_os_tsd_get_direct(__TSD_ERRNO)=ENOMEM;
    return p;
}
static void *zeroed(malloc_zone_t *z,size_t count,size_t n) {
    size_t total;
    if(__builtin_mul_overflow(count,n,&total)) {
        *(int *)_os_tsd_get_direct(__TSD_ERRNO)=ENOMEM;
        return NULL;
    }
    // The arena clears on release. XNU supplies fresh anonymous pages.
    return take(z,total);
}
static size_t extent(malloc_zone_t *z,const void *p) {
    if(!index_of(z)) return mfm_alloc_size(p);
    for(unsigned k=0;k<slots;k++) if(regions[k].ptr==p) return regions[k].size;
    return 0;
}
static boolean_t claims(malloc_zone_t *z,void *p) {
    if(!index_of(z)) return mfm_claimed_address(p);
    for(unsigned k=0;k<slots;k++)
        if((uintptr_t)p-(uintptr_t)regions[k].ptr<regions[k].size) return true;
    return false;
}
static malloc_zone_t *_find_registered_zone(const void *p,size_t *size,bool known) {
    CHECK(!size && !known);
    for(unsigned i=0;i<2;i++)
        if(registry[i]->size(registry[i],p)) return registry[i];
    return NULL;
}
static void drop(malloc_zone_t *z,void *p) {
    if(!p) return;
    unsigned i=index_of(z);
    CHECK(live[i] && extent(z,p));
    live[i]--;
    if(!i) { mfm_free(p); return; }
    for(unsigned k=0;k<slots;k++) if(regions[k].ptr==p) {
        CHECK(!syscall6(73,(long)p,regions[k].mapped,0,0,0,0));
        regions[k]=(typeof(regions[k])){0};
        return;
    }
    bad_zone(__LINE__);
}
static void *resize_zone(malloc_zone_t *z,void *p,size_t n) {
    CHECK(pthread_self()->zone_type);
    size_t old=p ? extent(z,p) : 0;
    CHECK(!p || old);
    unsigned char *q=take(z,n);
    if(q) {
        for(size_t i=0;i<old && i<n;i++) q[i]=((unsigned char *)p)[i];
        drop(z,p);
    }
    return q;
}
static unsigned batch(malloc_zone_t *z,size_t n,void **out,unsigned count) {
    unsigned i=0;
    while(i<count && (out[i]=take(z,n))) i++;
    return i;
}

void zones_begin(void) {
    registry[0]=&early;
    registry[1]=&pages;
    for(unsigned i=0;i<2;i++) {
        malloc_zone_t *z=registry[i];
        z->version=13;
        z->size=extent; z->malloc=take; z->calloc=zeroed;
        z->free=drop; z->realloc=resize_zone; z->claimed_address=claims;
        z->batch_malloc=batch;
    }
    int *err=_os_tsd_get_direct(__TSD_ERRNO);
    int saved=*err;
    CHECK(malloc_default_zone()==&early && !malloc_zone_from_ptr(NULL) && !malloc_zone_from_ptr(&saved));
    for(unsigned i=0;i<2;i++) {
        malloc_zone_t *z=registry[i];
        void *out[10];
        unsigned n=malloc_zone_batch_malloc(z,73,out,10);
        CHECK(n==(i ? slots : 10));
        for(unsigned k=0;k<n;k++) {
            CHECK(malloc_zone_from_ptr(out[k])==z && malloc_zone_claimed_address(z,(char *)out[k]+7));
            CHECK(!malloc_zone_claimed_address(registry[1-i],out[k]));
            for(unsigned j=0;j<73;j++) ((unsigned char *)out[k])[j]=0xac;
        }
        // Reach the actual resize callback, below malloc.c's absolute limit.
        // The VM table is full and the early arena declines sizes over 16 KiB.
        *err=0;
        CHECK(!malloc_zone_realloc(z,out[0],page+1) && *err==ENOMEM);
        CHECK(!pthread_self()->zone_type && live[i]==n && malloc_zone_from_ptr(out[0])==z);
        for(unsigned k=0;k<73;k++) CHECK(((unsigned char *)out[0])[k]==0xac);
        malloc_zone_batch_free(z,out,n);
        *err=0;
        CHECK(!live[i] && !malloc_zone_calloc(z,SIZE_MAX,2) && *err==ENOMEM);
        *err=saved;
        unsigned char *p=malloc_zone_calloc(z,73,1);
        CHECK(p);
        for(unsigned j=0;j<73;j++) CHECK(!p[j]);
        p[72]=91;
        CHECK(!malloc_zone_realloc(z,p,SIZE_MAX) && p[72]==91 && !pthread_self()->zone_type);
        malloc_zone_free(z,p);
    }
    *err=saved;
}

// A worker takes ownership of a parent allocation, resizes it, and returns it.
void *zone_input(unsigned i) {
    unsigned char *p=malloc_zone_malloc(registry[i],81);
    CHECK(p);
    for(unsigned k=0;k<81;k++) p[k]=(unsigned char)(i+3*k);
    return p;
}
void *zone_process(unsigned i,void *p) {
    malloc_zone_t *z=malloc_zone_from_ptr(p);
    CHECK(z==registry[i] && !pthread_self()->zone_type);
    // Exercise both a caller-supplied type and the dispatcher's fallback.
    uint64_t tag=i ? 0x24a446 : 0;
    pthread_self()->zone_type=tag;
    unsigned char *q=malloc_zone_realloc(z,p,i ? 24000 : 512);
    CHECK(q && pthread_self()->zone_type==tag);
    pthread_self()->zone_type=0;
    for(unsigned k=0;k<81;k++) CHECK(q[k]==(unsigned char)(i+3*k));
    q[i ? 23999 : 511]=0x77;
    return q;
}
void zone_result(unsigned i,void *p) {
    CHECK(malloc_zone_from_ptr(p)==registry[i] && ((unsigned char *)p)[i ? 23999 : 511]==0x77);
    malloc_zone_free(registry[i],p);
    CHECK(!live[i]);
}
