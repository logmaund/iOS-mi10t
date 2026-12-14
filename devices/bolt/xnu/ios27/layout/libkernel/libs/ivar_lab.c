#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#define REQUIRE(e) do { if(!(e)) { say("LIBKERNEL field test failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern int ivar_client(ClassRecord *,ClassRecord *,ClassRecord *,ClassRecord *);
static unsigned complete;
unsigned lab_ivar_expected(void) {
    // Four compiled receivers, two mutators, two values, subclass and nil init.
    return complete?10:0;
}
int lab_ivar_test(void) {
    ClassRecord *event=lab_proxy_class("SBContinuitySessionSystemEvent");
    ClassRecord *element=lab_proxy_class("SBSwitcherAccessoryLayoutElement");
    ClassRecord *timer=lab_proxy_class("SBIdleTimerConfigurationDisablesTimerSetting");
    ClassRecord *vector=lab_proxy_class("SBDeviceMotionVector");
    ClassRecord *icon=lab_proxy_class("SBIconController");
    REQUIRE(event && element && timer && vector && !lab_live_instances());
    REQUIRE(!objc_opt_new(vector) && !objc_alloc_init(event));
    REQUIRE(ivar_client(event,element,timer,vector) && !lab_live_instances());
    ClassRecord *child=lab_proxy_class("SBFullKeyboardAccessUISceneController");
    const LabIvar *v=class_getInstanceVariable(child,"_sceneIDGeneration");
    REQUIRE(v && v==class_getInstanceVariable(class_getSuperclass(child),"_sceneIDGeneration"));
    REQUIRE(ivar_getOffset(v)==24 && !strcmp(ivar_getName(v),"_sceneIDGeneration"));
    REQUIRE(!strcmp(ivar_getTypeEncoding(v),"Q") && !class_getInstanceVariable(child,"_absent"));
    REQUIRE(!class_getInstanceVariable(object_getClass(child),"_sceneIDGeneration"));
    Counter *obj=objc_alloc_init(child);
    uint64_t word=0xfedcba9876543210ULL,readback=0;
    REQUIRE(obj && lab_scalar(obj,v,"Q",&word,8,true) && lab_scalar(obj,v,"Q",&readback,8,false));
    REQUIRE(word==readback && !lab_scalar(obj,v,"q",&word,8,true) && !lab_scalar(obj,v,"Q",&word,4,true));
    REQUIRE(!lab_scalar(obj,class_getInstanceVariable(timer,"_precedence"),"Q",&word,8,true));
    LabIvar forged=*v;
    forged.offset=0;
    REQUIRE(!lab_scalar(obj,&forged,"Q",&word,8,true) && ivar_getOffset(&forged)==-1);
    REQUIRE(!lab_scalar(obj,class_getInstanceVariable(child,"isa"),"#",&word,8,true));
    for(size_t i=sizeof(void *);i<class_getInstanceSize(child);i++)
        if(i<24 || i>=32) REQUIRE(!((uint8_t *)obj)[i]);
    REQUIRE(obj->isa==child);
    objc_release(obj);

    Counter *weak=NULL;
    obj=objc_alloc(event);
    REQUIRE(obj && lab_reject_init(obj) && objc_storeWeak(&weak,obj)==obj);
    REQUIRE(!objc_msgSend(obj,"initWithType:",42) && !weak && !lab_live_instances());
    for(unsigned i=0;i<2;i++) {
        ClassRecord *cls=lab_proxy_class(i?"SBSAAbstractDictionaryBackedPreferencesMutator":
                                          "SBSAAbstractDictionaryBackedContextMutator");
        Counter *mutator=objc_alloc(cls),*value=objc_alloc_init(icon);
        REQUIRE(mutator && value && objc_storeWeak(&weak,value)==value);
        const LabIvar *slot=class_getInstanceVariable(cls,"_mutatable");
        REQUIRE(slot && ivar_getOffset(slot)==8 && slot->access==FieldStrong);
        uintptr_t result;
        REQUIRE(lab_proxy_send(mutator,cls,"mutatable",0,&result)==LAB_MISSING);
        REQUIRE(objc_msgSend(mutator,"initWithMutatableInstance:",(uintptr_t)value)==(uintptr_t)mutator);
        REQUIRE(lab_proxy_send(mutator,cls,"initWithMutatableInstance:",0,&result)==LAB_MISSING);
        REQUIRE(!lab_store_object(mutator,slot,mutator) && !lab_store_object(value,slot,mutator));
        REQUIRE(!lab_store_object(value,class_getInstanceVariable(icon,"_iconModel"),mutator));
        objc_release(value);
        REQUIRE(weak==value && lab_retain_count(value)==1 && object_getIvar(mutator,slot)==value);
        object_setIvar(mutator,slot,value);
        REQUIRE(weak==value && objc_msgSend(mutator,"mutatable",0)==(uintptr_t)value);
        if(!i) {
            object_setIvar(mutator,slot,NULL);
            REQUIRE(!weak && !object_getIvar(mutator,slot));
        }
        objc_release(mutator);
        REQUIRE(!weak && !lab_live_instances());
    }
    complete=1;
    return 1;
}
