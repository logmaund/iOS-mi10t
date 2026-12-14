#if !__has_feature(ptrauth_calls)
#error This test requires the ARM64e ABI
#endif

typedef int (*Function)(int);
typedef const int *Data;
typedef struct {
    Function plain;
    Function __ptrauth(0,1,0) bound;
    Data __ptrauth(2,1,37) data;
    Function local;
    Function __ptrauth(0,1,0) rebased;
    Function __ptrauth(0,1,23) tagged;
    Data __ptrauth(2,1,41) constant;
#define SLOT(name,type,key,ad,div,target,check) type __ptrauth(key,ad,div) name;
#include "slots.inc"
#undef SLOT
} Table;
_Static_assert(sizeof(Table)==212*8, "seven reference slots plus 205 profiles");
