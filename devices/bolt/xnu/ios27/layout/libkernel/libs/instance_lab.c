#include "init.h"
#include "objc_runtime.h"
#include "system_lab.h"
#include "byte_strings.h"

#define CHECK(e) do { if(!(e)) { say("LIBKERNEL instance failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern int instance_client(ClassRecord *);
#define SEND0(fn,sel) \
    uintptr_t fn(void *,void *) __asm__("_objc_msgSend$" sel); \
    uintptr_t fn(void *obj,void *unused) { return objc_msgSend(obj,sel,0); }
#define SEND1(fn,sel) \
    uintptr_t fn(void *,void *,uintptr_t) __asm__("_objc_msgSend$" sel); \
    uintptr_t fn(void *obj,void *unused,uintptr_t arg) { return objc_msgSend(obj,sel,arg); }
SEND0(send_alloc,"alloc")
SEND0(send_init,"init")
SEND0(send_new,"new")
SEND0(send_hash,"hash")
SEND0(send_count,"retainCount")
SEND1(send_equal,"isEqual:")
SEND1(send_member,"isMemberOfClass:")

static uint64_t digest=14695981039346656037ULL,total;
static unsigned made,spring,skipped;
static unsigned complete;
unsigned lab_instance_expected(void) {
    // Two compiled clients with two objects each, three explicit objects,
    // 32 live instances and one unsuccessful slot claim with storage returned.
    return complete?4+3+32+1+made:0;
}
static void mix_word(uint64_t value) {
    for(unsigned i=0;i<8;i++) {
        digest=(digest^(uint8_t)value)*1099511628211ULL;
        value>>=8;
    }
}
static int exercise_catalog(void) {
    for(uint32_t k=2;k<=2*lab_table_count();k+=2) {
        ClassRecord *cls=lab_proxy_class(lab_table_name(k));
        CHECK(cls && lab_proxy_key(cls)==k);
        size_t raw=lab_instance_bytes(k),bytes=class_getInstanceSize(cls);
        CHECK(bytes>=raw && bytes-raw<8 && !(bytes&7));
        bool allowed=lab_instance_eligible(cls);
        mix_word(k); mix_word(raw); mix_word(allowed);
        Counter *obj=objc_opt_new(cls);
        if(!allowed) {
            CHECK(!obj && !objc_alloc_init(cls));
            skipped++;
            continue;
        }
        CHECK(obj && obj->isa==cls && lab_initialized(obj) && lab_retain_count(obj)==1);
        CHECK(bytes>=sizeof(void *) && malloc_size(obj)>=bytes);
        CHECK(object_getIndexedIvars(obj)==(uint8_t *)obj+bytes);
        for(size_t i=sizeof(void *);i<bytes;i++) CHECK(!((uint8_t *)obj)[i]);
        made++;
        spring+=lab_springboard_class(k);
        total+=raw;
        objc_release(obj);
        CHECK(!lab_live_instances());
    }
    return 1;
}

int lab_instance_test(void) {
    ClassRecord *icon=lab_proxy_class("SBIconController"),*root=lab_proxy_class("NSObject");
    ClassRecord *view=lab_proxy_class("SBIconView");
    CHECK(root && icon && view && !lab_init_order(root) && !lab_init_order(icon));
    CHECK(!objc_alloc(NULL) && !objc_alloc(object_getClass(icon)) && !objc_alloc_init(view));
    CHECK(!class_createInstance(icon,SIZE_MAX) && !class_createInstance(icon,1024*1024));
    uintptr_t value;
    CHECK(lab_proxy_send(view,object_getClass(view),"new",0,&value)==LAB_METADATA && !value);
    CHECK(lab_proxy_send(icon,object_getClass(icon),"allocWithZone:",1,&value)==LAB_METADATA);
    CHECK(!lab_live_instances() && instance_client(icon) && !lab_live_instances());
    CHECK(lab_init_order(root)==1 && lab_init_order(icon)==2 && !lab_init_order(view));
    CHECK(instance_client(root) && lab_init_order(root)==1 && lab_init_order(icon)==2);

    ClassRecord *small=lab_proxy_class("SBPearlInterlockObserver");
    CHECK(small && lab_instance_bytes(lab_proxy_key(small))==17 && class_getInstanceSize(small)==24);
    Counter *padded=class_createInstance(small,8);
    CHECK(padded && malloc_size(padded)>=32);
    uint8_t *indexed=object_getIndexedIvars(padded);
    CHECK(indexed==(uint8_t *)padded+24 && !((uintptr_t)indexed&7));
    memset(indexed,0x3c,8);
    CHECK(objc_msgSend(padded,"init",0)==(uintptr_t)padded);
    for(unsigned i=8;i<32;i++) CHECK(((uint8_t *)padded)[i]==(i<24?0:0x3c));
    objc_release(padded);

    Counter *obj=class_createInstance(icon,19);
    CHECK(obj && !lab_initialized(obj) && class_getInstanceSize(icon)==376);
    uint8_t *bytes=(uint8_t *)obj,*tail=object_getIndexedIvars(obj);
    CHECK(tail==bytes+376 && malloc_size(obj)>=395);
    for(unsigned i=8;i<395;i++) CHECK(!bytes[i]);
    memset(bytes+8,0x53,368);
    memset(tail,0xa7,19);
    CHECK(objc_msgSend(obj,"init",0)==(uintptr_t)obj && lab_initialized(obj));
    CHECK(!lab_reject_init(obj) && !objc_msgSend(obj,"isProxy",0));
    CHECK(objc_msgSend(obj,"retain",0)==(uintptr_t)obj && objc_msgSend(obj,"retainCount",0)==2);
    CHECK(!objc_msgSend(obj,"release",0) && lab_retain_count(obj)==1);
    for(unsigned i=8;i<395;i++) CHECK(bytes[i]==(i<376?0x53:0xa7));
    Counter *weak=NULL,*other=NULL;
    CHECK(objc_storeWeak(&weak,obj)==obj && objc_storeWeak(&other,obj)==obj);
    void *pool=objc_autoreleasePoolPush();
    CHECK(objc_msgSend(obj,"autorelease",0)==(uintptr_t)obj);
    Counter *held=objc_loadWeakRetained(&weak);
    objc_autoreleasePoolPop(pool);
    CHECK(held==obj && weak==obj && other==obj && lab_retain_count(held)==1);
    objc_release(held);
    CHECK(!weak && !other && !lab_live_instances());

    obj=(Counter *)objc_msgSend(icon,"allocWithZone:",0);
    CHECK(obj && objc_storeWeak(&weak,obj)==obj && lab_reject_init(obj));
    CHECK(!objc_msgSend(obj,"init",0) && !weak && !lab_live_instances());
    Counter *batch[32];
    for(unsigned i=0;i<32;i++) CHECK((batch[i]=objc_alloc_init(icon))!=NULL);
    CHECK(lab_live_instances()==32 && !objc_opt_new(icon));
    for(unsigned i=0;i<32;i++) objc_release(batch[i]);
    CHECK(!lab_live_instances() && exercise_catalog());
    CHECK(lab_init_order(icon)==2 && !lab_live_instances());
    complete=1;
    return 1;
}
void lab_instance_report(void) {
    say("LIBKERNEL instances "); say_number(made); say(" initialized ");
    say_number(spring); say(" SpringBoard "); say_number(skipped); say(" unsupported\n");
    say("LIBKERNEL instances "); say_number(total); say(" bytes checked digest ");
    say_number(digest); say("\n");
    say("LIBKERNEL instances compiled client, class init order, ownership, weak slots and pools passed\n");
    say("LIBKERNEL instances overflow, exhaustion, failed init and recycling passed\n");
}
