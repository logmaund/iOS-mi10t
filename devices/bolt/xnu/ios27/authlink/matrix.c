// Each entry is a compiler-typed pointer to one of four project symbols.
// The generated list supplies only a type, a policy, and a fixed symbol name.
typedef int (*Function)(int);
typedef const int *Data;
extern int bolt_value(int);
extern const int bolt_bias;
static int adjust(int x) { return x+1; }
static const int local_bias=7;

typedef struct {
#define SLOT(name,type,key,ad,div,target,check) type __ptrauth(key,ad,div) name;
#include "slots.inc"
#undef SLOT
} Matrix;

#ifdef GUEST
// A static guest has no dynamic loader. Populate the same typed fields at runtime.
static volatile Matrix matrix;
#else
static volatile Matrix matrix __attribute__((section("__DATA,__matrix")))={
#define SLOT(name,type,key,ad,div,target,check) .name=target,
#include "slots.inc"
#undef SLOT
};
#endif

static __attribute__((noinline)) void assign(volatile Matrix *m) {
#define SLOT(name,type,key,ad,div,target,check) m->name=target;
#include "slots.inc"
#undef SLOT
}

static __attribute__((noinline)) int validate(volatile Matrix *m) {
#define SLOT(name,type,key,ad,div,target,check) if(!(check)) return 0;
#include "slots.inc"
#undef SLOT
    return 1;
}

int check_matrix(void) {
    unsigned char snapshot[sizeof(Matrix)];
    volatile unsigned char *bytes=(volatile unsigned char *)&matrix;
#ifdef GUEST
    assign(&matrix);
#endif
    if(!validate(&matrix)) return 0;
    for(unsigned i=0;i<sizeof(Matrix);i++) snapshot[i]=bytes[i];
    assign(&matrix);
    unsigned changed=0;
    for(unsigned i=0;i<sizeof(Matrix);i++) changed|=snapshot[i]^bytes[i];
    return !changed && validate(&matrix);
}
