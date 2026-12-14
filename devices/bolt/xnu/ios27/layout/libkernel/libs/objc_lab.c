#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#include "system_lab.h"

static __attribute__((noreturn)) void failure(int line) {
    say("LIBKERNEL ObjC failure "); say_number(line); say("\n");
    syscall6(SYS_exit,247,0,0,0,0,0);
    __builtin_unreachable();
}
#define REQUIRE(x) do { if(!(x)) failure(__LINE__); } while(0)

// Clang reserves x1 in the selector-specific entry points. Forward the
// actual receiver and arguments to the same implementation as dynamic calls.
uintptr_t advance_stub(void *,void *,uintptr_t) __asm__("_objc_msgSend$advance:");
uintptr_t total_stub(void *,void *) __asm__("_objc_msgSend$total");
uintptr_t advance_stub(void *obj,void *unused,uintptr_t n) {
    return objc_msgSend(obj,sel_registerName("advance:"),n);
}
uintptr_t total_stub(void *obj,void *unused) {
    return objc_msgSend(obj,sel_registerName("total"),0);
}

void run_objc_lab(void) {
    lab_classes_init();
    ClassRecord *root=objc_getClass("NSObject");
    ClassRecord *base=objc_lookUpClass("LabAccumulator"),*child=objc_getClass("LabDouble");
    REQUIRE(root==&lab_root && base && child && !objc_getClass("Missing"));
    REQUIRE(object_getClass(root)==&lab_meta && object_getClass(&lab_meta)==&lab_meta);
    REQUIRE(root->cache_address==(uintptr_t)_objc_empty_cache);
    REQUIRE(class_isMetaClass(object_getClass(child)) && !class_isMetaClass(child));
    REQUIRE(class_getSuperclass(child)==base && class_getSuperclass(base)==root &&
            !class_getSuperclass(root) && class_getSuperclass(object_getClass(child))==object_getClass(base));
    REQUIRE(!strcmp(class_getName(child),"LabDouble") && objc_opt_class(child)==child);
    char mutable[]="advance:";
    const char *advance=sel_registerName(mutable),*total=sel_getUid("total");
    mutable[0]='X';
    REQUIRE(advance==sel_getUid("advance:") && !strcmp(sel_getName(advance),"advance:"));
    REQUIRE(class_respondsToSelector(child,total) && !class_respondsToSelector(root,total));
    REQUIRE(class_getInstanceMethod(child,total)==class_getInstanceMethod(base,total));
    REQUIRE(class_getInstanceMethod(child,advance)!=class_getInstanceMethod(base,advance));
    REQUIRE(!class_getInstanceMethod(child,"absent") && !class_getMethodImplementation(child,"absent"));
    REQUIRE(!class_createInstance(child,SIZE_MAX) && !class_createInstance(&lab_meta,0));
    REQUIRE(!objc_alloc(NULL) && !objc_alloc_init(NULL) && !objc_msgSend(NULL,advance,1));
    REQUIRE(!objc_client(NULL,123,NULL) && !object_getClass(NULL));
    Counter *plain=class_createInstance(root,17);
    REQUIRE(plain && malloc_size(plain)>=class_getInstanceSize(root)+17);
    unsigned char *tail=object_getIndexedIvars(plain);
    REQUIRE(tail==(unsigned char *)plain+sizeof(Counter));
    for(unsigned i=0;i<17;i++) REQUIRE(!tail[i]);
    tail[16]=42;
    REQUIRE(objc_msgSend(plain,"init",0)==(uintptr_t)plain && tail[16]==42);
    Counter *temporary=NULL;
    REQUIRE(objc_storeWeak(&temporary,(Counter *)child)==(Counter *)child &&
            objc_loadWeakRetained(&temporary)==(Counter *)child);
    objc_destroyWeak(&temporary);
    REQUIRE(!temporary && objc_storeWeak(&temporary,plain)==plain);

    void *outer=objc_autoreleasePoolPush();
    Counter *a=objc_alloc(base);
    REQUIRE(a && objc_msgSend(a,"init",0)==(uintptr_t)a);
    REQUIRE(objc_autorelease(a)==a && objc_client(a,5,plain)==12 && !temporary);
    objc_destroyWeak(&temporary);
    REQUIRE(objc_opt_self(a)==a && !objc_opt_isKindOfClass(a,child));
    Counter *weak=NULL,*watch=NULL;
    REQUIRE(objc_storeWeak(&weak,a)==a);
    void *inner=objc_autoreleasePoolPush();
    Counter *b=objc_alloc_init(child);
    REQUIRE(b && objc_autorelease(b)==b && objc_opt_class(b)==child);
    REQUIRE(objc_opt_isKindOfClass(b,child) && objc_opt_isKindOfClass(b,base) &&
            objc_opt_isKindOfClass(b,root) && !strcmp(object_getClassName(b),"LabDouble"));
    REQUIRE(objc_opt_respondsToSelector(b,total) && !objc_opt_respondsToSelector(b,"absent"));
    uintptr_t wide=((uintptr_t)1<<36)+3;
    REQUIRE(objc_client(b,wide,NULL)==2*(1+2*wide));
    Super s={(ClassRecord *)b,child};
    REQUIRE(objc_msgSendSuper2(&s,advance,5)==6+2*wide);
    WordMethod imp=object_getMethodImplementation(b,total);
    REQUIRE(imp && imp==class_getMethodImplementation(base,total) && imp(b,total,0)==6+2*wide);
    REQUIRE(objc_storeWeak(&weak,b)==b && objc_storeWeak(&watch,b)==b);
    Counter *c=objc_opt_new(child);
    REQUIRE(c && objc_client(c,7,NULL)==30 && objc_storeWeak(&weak,c)==c);
    Counter *held=objc_loadWeakRetained(&watch);
    REQUIRE(held==b);
    objc_autoreleasePoolPop(inner);
    REQUIRE(watch==b && weak==c && objc_msgSend(held,total,0)==6+2*wide);
    objc_release(held);
    REQUIRE(!watch && weak==c && !objc_loadWeakRetained(&watch));
    REQUIRE(objc_msgSend(a,total,0)==6 && objc_vectors(a,c)==0xc84a0a14db8c3f25UL);
    objc_release(c);
    REQUIRE(!weak && objc_msgSend(a,total,0)==0x6158c1897ce39ac6UL);
    REQUIRE(objc_storeWeak(&weak,a)==a);
    objc_autoreleasePoolPop(outer);
    REQUIRE(!weak && !watch);
    objc_destroyWeak(&weak);
    objc_destroyWeak(&watch);
}
