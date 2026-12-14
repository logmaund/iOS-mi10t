typedef int (*Callback)(int);

static __attribute__((noinline)) int transform(int x) { return 7*x+2; }
static __attribute__((noinline)) int run(Callback fn,int x) { return fn(x)+1; }

#if __has_feature(ptrauth_calls)
#define QUAL(n) __ptrauth(0,0,n)
#else
#define QUAL(n)
#endif
// Compare object representations for three legitimate typed callback slots.
static __attribute__((noinline)) int different(const volatile void *x,const volatile void *y) {
    const volatile unsigned char *a=x, *b=y;
    unsigned changes=0;
    for(unsigned i=0;i<sizeof(Callback);i++) changes|=a[i]^b[i];
    return changes!=0;
}
static int check_callbacks(void) {
#if __has_feature(ptrauth_calls)
    PRINT("ABI arm64e entered");
#else
    PRINT("ABI arm64 entered");
#endif
    Callback volatile standard=transform;
    struct { Callback QUAL(17) fn; } volatile first;
    first.fn=standard;
    struct { Callback QUAL(31) fn; } volatile second;
    second.fn=standard;
    struct { Callback QUAL(47) fn; } volatile third;
    third.fn=standard;
    int varied=different(&first,&second) || different(&second,&third);
    if(varied) PRINT("ABI callback representations distinct");
    else PRINT("ABI callback representations identical");
    if(run(standard,2)!=17 || first.fn(3)!=23 || second.fn(4)!=30 || third.fn(5)!=37) return 90;
    PRINT("ABI four calls passed");
#if __has_feature(ptrauth_calls)
    return varied?67:66;
#else
    return varied?91:65;
#endif
}
