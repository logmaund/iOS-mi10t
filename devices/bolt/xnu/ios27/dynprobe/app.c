#include "slots.h"
extern const int bolt_bias;
extern int bolt_value(int);
static const int local_bias=7;
static int adjust(int x) { return x+1; }

static volatile Table table __attribute__((section("__DATA,__bolt")))={
    bolt_value, bolt_value, &bolt_bias, adjust, adjust, adjust, &local_bias,
#define SLOT(name,type,key,ad,div,target,check) .name=target,
#include "slots.inc"
#undef SLOT
};

#if defined(STARTUP_TEST) || defined(CLASS_TEST)
static volatile unsigned receipt __attribute__((section("__DATA,__receipt")))=0;
#endif

static __attribute__((noinline)) int validate(volatile Table *m,int bolt_bias) {
#define SLOT(name,type,key,ad,div,target,check) if(!(check)) return 0;
#include "slots.inc"
#undef SLOT
    return 1;
}

int main(void) {
    const int bias=*table.data;
    if((bias!=2 && bias!=4) || *table.constant!=7 ||
       table.plain(5)!=15+bias || table.bound(10)!=30+bias ||
       table.local(1)!=2 || table.rebased(2)!=3 || table.tagged(3)!=4)
        return 91;
    if(!validate(&table,bias)) return 92;
    int result=table.tagged(table.plain(5)+table.bound(10)+*table.constant);
#ifdef STARTUP_TEST
    if(receipt==1234) return result+1;
    if(receipt!=3412) return 93;
#endif
#ifdef CLASS_TEST
    if(receipt==7) return result+2;
    if(receipt!=5) return 94;
#endif
    return result;
}
