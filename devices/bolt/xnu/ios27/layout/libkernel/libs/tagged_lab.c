#include "init.h"
#include "tagged.h"

static __attribute__((noreturn)) void failure(int line) {
    say("LIBKERNEL tagged failure "); say_number(line); say("\n");
    syscall6(SYS_exit,249,0,0,0,0,0);
    __builtin_unreachable();
}
#define REQUIRE(x) do { if(!(x)) failure(__LINE__); } while(0)

void run_tagged(void) {
    ClassRecord *cls=objc_getClass("LabImmediate");
    REQUIRE(cls && !objc_alloc(cls) && !objc_getClass("SBIconController"));
    REQUIRE(!lab_is_tagged(NULL) && !lab_is_tagged(cls) && !lab_tag_class(cls));
    REQUIRE(!lab_tag_register(7,cls) && !lab_tag_register(264,cls) &&
            !lab_tag_register(1,NULL) && !lab_tag_register(1,&lab_meta));
    REQUIRE(!lab_encode_tag(7,0) && !lab_encode_tag(264,0));
    REQUIRE(objc_debug_taggedpointer_mask==(1ULL<<63));
    REQUIRE(!(objc_debug_taggedpointer_obfuscator&0xc000000000000007ULL));
    unsigned seen=0,valid=0;
    for(unsigned i=0;i<8;i++) {
        REQUIRE(objc_debug_tag60_permutations[i]<8);
        seen|=1u<<objc_debug_tag60_permutations[i];
    }
    REQUIRE(seen==255 && objc_debug_tag60_permutations[7]==7);
    REQUIRE((uintptr_t)lab_encode_tag(0,0)==0xa5b354cc3717fa84ULL);
    REQUIRE((uintptr_t)lab_encode_tag(8,0)==0xa5b354cc3717fa87ULL);
    REQUIRE((uintptr_t)lab_encode_tag(136,1)==0xc00000000000000fULL);
    const char *cmd=sel_registerName("total");
    void *pool=objc_autoreleasePoolPush();
    for(unsigned i=0;i<264;i++) {
        if(i==7) continue;
        REQUIRE(!object_getClass(lab_encode_tag(i,0)));
        _objc_registerTaggedPointerClass(i,cls);
        REQUIRE(lab_tag_register(i,cls) && !lab_tag_register(i,&lab_root));
        unsigned width=i<7?60:52;
        uintptr_t sign=1ULL<<(width-1);
        REQUIRE(!lab_encode_tag(i,sign*2));
        uintptr_t cases[]={0,1,sign-1,sign,2*sign-1};
        intptr_t expected[]={0,1,(intptr_t)sign-1,-(intptr_t)sign,-1};
        for(unsigned n=0;n<5;n++) {
            Counter *obj=lab_encode_tag(i,cases[n]);
            unsigned tag;
            uintptr_t value;
            intptr_t signed_value;
            REQUIRE(lab_decode_tag(obj,&tag,&value,&signed_value));
            REQUIRE(tag==i && value==cases[n] && signed_value==expected[n]);
            REQUIRE(objc_opt_class(obj)==cls && objc_opt_isKindOfClass(obj,&lab_root));
            REQUIRE(!object_getIndexedIvars(obj) && objc_msgSend(obj,cmd,0)==value);
        }
        Counter *obj=lab_encode_tag(i,i),*weak=NULL;
        REQUIRE(objc_retain(obj)==obj && objc_autorelease(obj)==obj);
        REQUIRE(objc_storeWeak(&weak,obj)==obj && objc_loadWeakRetained(&weak)==obj);
        objc_release(obj);
        objc_release(obj);
        REQUIRE(weak==obj);
        objc_destroyWeak(&weak);
        REQUIRE(!weak);
        valid++;
    }
    objc_autoreleasePoolPop(pool);
    REQUIRE(valid==263);
}
