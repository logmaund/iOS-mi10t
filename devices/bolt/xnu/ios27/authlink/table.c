// A fixed, project-owned ABI. Only typed C assignments create pointers.
// No address or target is supplied by the metadata reader.
#if !__has_feature(ptrauth_calls)
#error Requires arm64e
#endif
#ifdef GUEST
#include "init.h"
static long output;
#define REPORT(s) syscall6(SYS_write,output,(long)(s "\n"),sizeof(s),0,0,0)
#else
#include <stdio.h>
#include <dlfcn.h>
extern int check_matrix(void);
#define REPORT(s) puts(s)
#endif

#include "api.h"
extern const int bolt_bias;
extern int bolt_value(int);
static const int local_bias = 7;
static __attribute__((noinline)) int adjust(int x) { return x+1; }

typedef struct {
    Function plain;
    Function __ptrauth(0,1,0) bound;
    Data __ptrauth(2,1,37) data;
    Function local;
    Function __ptrauth(0,1,0) rebased;
    Function __ptrauth(0,1,23) tagged;
    Data __ptrauth(2,1,41) constant;
} Table;
_Static_assert(sizeof(Table)==56, "seven slots");

#ifdef GUEST
static volatile Table table;
#else
static volatile Table table __attribute__((section("__DATA,__bolt"))) = {
    bolt_value, bolt_value, &bolt_bias, adjust, adjust, adjust, &local_bias
};
#endif

static __attribute__((noinline)) int same_bytes(const volatile void *lhs,const volatile void *rhs,unsigned size) {
    const volatile unsigned char *a=lhs,*b=rhs;
    unsigned diff=0;
    for(unsigned i=0;i<size;i++) diff|=a[i]^b[i];
    return diff==0;
}

// Check different storage locations on the same target. An identical set of
// representations cannot serve as evidence that signing is working.
static __attribute__((noinline)) int diverse(Function f,Data d) {
    struct { Function __ptrauth(0,1,0) fn; } volatile a={f},b={f},c={f};
    struct { Data __ptrauth(2,1,37) ptr; } volatile x={d},y={d},z={d};
    int code=!same_bytes(&a,&b,8) || !same_bytes(&b,&c,8);
    int data=!same_bytes(&x,&y,8) || !same_bytes(&y,&z,8);
    if(code) REPORT("AUTH IA distinct");
    else REPORT("AUTH IA identical");
    if(data) REPORT("AUTH DA distinct");
    else REPORT("AUTH DA identical");
    return code && data;
}

static __attribute__((noinline)) void bind_table(volatile Table *t, Function fn, Data bias) {
    t->plain=fn;
    t->bound=fn;
    t->data=bias;
    t->local=adjust;
    t->rebased=adjust;
    t->tagged=adjust;
    t->constant=&local_bias;
}

static __attribute__((noinline)) int evaluate(volatile Table *t) {
    int bias=*t->data;
    if(t->plain(5)!=15+bias || t->bound(10)!=30+bias || *t->constant!=7 ||
       t->local(1)!=2 || t->rebased(2)!=3 || t->tagged(3)!=4) return 91;
    return t->tagged(t->plain(5)+t->bound(10)+*t->constant);
}

#ifndef GUEST
// The alternate library is a second build of leaf.c in the private test directory.
// Keep it loaded until every slot refers to the original provider again.
static int switch_provider(int original,const unsigned char *before) {
    void *handle=dlopen("./libAlternate.dylib",RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
    if(!handle) return 96;
    Provider (*provider)(void)=(Provider (*)(void))dlsym(handle,"bolt_provider");
    if(!provider) { dlclose(handle); return 97; }
    Provider alt=provider();
    if(alt.fn==bolt_value || alt.bias==&bolt_bias) { dlclose(handle); return 98; }
    bind_table(&table,alt.fn,alt.bias);
    int changed=evaluate(&table);
    bind_table(&table,bolt_value,&bolt_bias);
    if(dlclose(handle)!=0 || changed!=(original==57?61:57) ||
       !same_bytes(before,&table,sizeof(Table)) || evaluate(&table)!=original) return 99;
    printf("AUTH live switch %d -> %d -> %d\n",original,changed,original);
    return original;
}
#endif

static int test(void) {
    if(!diverse(bolt_value,&bolt_bias)) {
        REPORT("AUTH stopped before binding");
        return 74;
    }
#ifndef GUEST
    int original=evaluate(&table);
    if(original!=57 && original!=61) return 92;
    unsigned char before[sizeof(Table)];
    for(unsigned i=0;i<sizeof(Table);i++) before[i]=((volatile unsigned char *)&table)[i];
#endif
    bind_table(&table,bolt_value,&bolt_bias);
    int result=evaluate(&table);
#ifdef GUEST_MATRIX
    extern int check_matrix(void);
    if(!check_matrix()) return 95;
    REPORT("AUTH 205 profiles passed");
#endif
#ifndef GUEST
    if(result!=original || !same_bytes(before,&table,sizeof(Table))) return 93;
    REPORT("AUTH all seven slots match dyld");
    if(!check_matrix()) return 95;
    REPORT("AUTH profile matrix matches dyld");
    result=switch_provider(original,before);
#endif
    return result;
}

#ifdef GUEST
__asm__(".globl _start\n_start:\n\tmov x0, sp\n\tand sp, x0, #-16\n\tb _probe\n");
__attribute__((noreturn)) void probe(void) {
    output=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    int status=output<0?94:test();
    syscall6(SYS_exit,status,0,0,0,0,0);
    __builtin_unreachable();
}
#else
int main(void) { return test(); }
#endif
