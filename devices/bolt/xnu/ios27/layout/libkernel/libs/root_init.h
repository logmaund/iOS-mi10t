// Independent class-start diagnostic. No controller, instance storage or
// ownership callbacks from the isolated geometry regression are used here.
ClassRecord *lab_start_controller_class,*lab_start_view_class;
#ifdef LAB_TEARDOWN
const unsigned char *lab_hash_receiver,*lab_colour_name;
const unsigned char **lab_colour_slot;
#endif
#ifdef LAB_WEAK_TABLE
extern void lab_ca_start_controller(ClassRecord *);
extern Counter *lab_ca_weak_factory(const void *);
extern bool lab_weak_cases(Counter *);
Counter *lab_hash_slot;
static Counter *hash_watch;
static unsigned factories,hash_claims,old_releases;
Counter *lab_hash_factory(const void *receiver) {
    if(!receiver || receiver!=lab_hash_receiver || hash_watch) __builtin_trap();
    Counter *t=lab_ca_weak_factory(receiver);
    if(!t || object_getClass(t)!=objc_getClass("NSConcreteHashTable") ||
       objc_storeWeak(&hash_watch,t)!=t) __builtin_trap();
    factories++;
    return t;
}
// Claim the factory's autoreleased result with an ordinary retain. The
// autorelease pool still owns its independent release.
Counter *lab_hash_claim(Counter *t) {
    if(!t || t!=hash_watch || lab_retain_count(t)!=1) __builtin_trap();
    hash_claims++;
    return objc_retain(t);
}
void lab_hash_drop(Counter *unused,Counter *old) {
    if(old || !lab_hash_slot || lab_hash_slot!=hash_watch) __builtin_trap();
    old_releases++;
    objc_release(old);
}
static int weak_factory_control(void) {
    REQUIRE(!lab_hash_slot && !hash_watch && !factories);
    void *pool=objc_autoreleasePoolPush();
    Counter *t=lab_hash_factory(lab_hash_receiver);
    REQUIRE(lab_weak_cases(t) && lab_retain_count(t)==1 && hash_watch==t);
    objc_autoreleasePoolPop(pool);
    REQUIRE(!hash_watch && !lab_hash_slot && factories==1 && !hash_claims && !old_releases);
    return 1;
}
#ifdef LAB_TRAIT_LOOKUP
#include "trait_lookup.h"
#endif
static int controller_table(ClassRecord *base) {
    REQUIRE(!lab_hash_slot && !hash_watch && factories==1);
    void *pool=objc_autoreleasePoolPush();
#ifdef LAB_AUTO_INIT
    REQUIRE(trait_subclass(base));
#else
    lab_ca_start_controller(base);
#endif
    REQUIRE(factories==2 && hash_claims==1 && old_releases==1);
    REQUIRE(lab_hash_slot && lab_hash_slot==hash_watch && lab_retain_count(lab_hash_slot)==2);
    objc_autoreleasePoolPop(pool);
    Counter *t=lab_hash_slot;
    REQUIRE(t && t==hash_watch && lab_retain_count(t)==1 && !objc_msgSend(t,"count",0));
#if defined(LAB_TRAIT_LOOKUP) && !defined(LAB_AUTO_INIT)
    REQUIRE(trait_subclass(base));
    REQUIRE(factories==2 && hash_claims==1 && old_releases==1);
    REQUIRE(lab_hash_slot==t && hash_watch==t && lab_retain_count(t)==1);
#endif
    Counter *member=objc_alloc_init(lab_proxy_class("UIResponder"));
    REQUIRE(member);
    objc_msgSend(t,"addObject:",(uintptr_t)member);
    objc_msgSend(t,"addObject:",(uintptr_t)member);
    REQUIRE(lab_retain_count(member)==1 && objc_msgSend(t,"count",0)==1);
    objc_release(member);
    REQUIRE(!objc_msgSend(t,"count",0) && lab_hash_slot==t);
    // End of isolated test. The guest owns cleanup of its relocated global.
    lab_hash_slot=NULL;
    objc_release(t);
    REQUIRE(!hash_watch);
    return 1;
}
#else
extern const void *lab_ca_start_controller(ClassRecord *);
#endif
extern const void *lab_ca_start_view(ClassRecord *);
#ifdef LAB_EXTENDED_SRGB
#include "extended_srgb.h"
#ifdef LAB_ANIMATION_REGISTRY
#include "animation_registry.h"
#endif
#endif
static unsigned init_queries;
ClassRecord *lab_init_class(ClassRecord *receiver) {
    init_queries++;
    return objc_opt_class(receiver);
}
static int root_init_stop(ClassRecord *base,ClassRecord *child,const char *owner,
                          const void *(*prefix)(ClassRecord *)) {
    LabMethod m;
    REQUIRE(base && child && class_getSuperclass(child)==base &&
            class_getSuperclass(base)==lab_proxy_class("UIResponder"));
    const char *ui="/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore";
    REQUIRE(lab_table_find(lab_proxy_key(object_getClass(child)),"initialize",&m) &&
            !strcmp(m.owner,owner) && !strcmp(m.source,ui) && !strcmp(m.types,"v16@0:8"));
    REQUIRE(lab_table_find(lab_proxy_key(child),"_objc_initiateDealloc",&m) &&
            !strcmp(m.source,ui) && !strcmp(m.owner,owner));
#ifdef LAB_CONTROLLER_LIFETIME
    REQUIRE(lab_proxy_bound(child,"_objc_initiateDealloc")==(base==lab_start_controller_class));
#else
    REQUIRE(!lab_proxy_bound(child,"_objc_initiateDealloc"));
#endif
    uintptr_t result=1;
    REQUIRE(lab_proxy_send(base,object_getClass(base),"initialize",0,&result)==LAB_METADATA && !result);
    unsigned before=init_queries;
#ifdef LAB_TEARDOWN
    REQUIRE(!lab_class_has_dealloc(base) && !lab_class_has_dealloc(child));
#ifdef LAB_WEAK_TABLE
    if(base==lab_start_controller_class) {
        REQUIRE(!prefix && controller_table(base));
    } else
#endif
    {
        const void *operand=prefix(base);
        REQUIRE(operand && operand==(base==lab_start_controller_class?lab_hash_receiver:lab_colour_name));
#ifdef LAB_EXTENDED_SRGB
        REQUIRE(base==lab_start_view_class && colour_handoff(operand));
#ifdef LAB_ANIMATION_REGISTRY
        REQUIRE(animation_probe(&colour_store));
#endif
#endif
    }
    unsigned expected=before+1;
#ifdef LAB_TRAIT_LOOKUP
    if(base==lab_start_controller_class) expected++;
#endif
    REQUIRE(init_queries==expected && lab_class_has_dealloc(base) && lab_class_has_dealloc(child));
#else
    REQUIRE(prefix(base)==base && init_queries==before+1);
#endif
    REQUIRE(!lab_instance_eligible(base) && !lab_instance_eligible(child));
    REQUIRE(!objc_alloc(base) && !objc_alloc(child));
    return 1;
}
static int root_init_boundary(void) {
    unsigned live=lab_live_instances();
    ClassRecord *responder=lab_proxy_class("UIResponder");
    REQUIRE(responder && lab_instance_eligible(responder));
    Counter *control=objc_alloc_init(responder),*weak=NULL;
    REQUIRE(control && lab_initialized(control) && object_getClass(control)==responder &&
            objc_storeWeak(&weak,control)==control && weak==control);
    objc_release(control);
    REQUIRE(!weak && lab_live_instances()==live);
    say("ROOTINIT UIResponder allocated and weak cleared\n");
#ifdef LAB_TEARDOWN
    REQUIRE(lab_test_dealloc());
    say("ROOTINIT local 4 disposals, 2 initiations, 1 deferred, weak cleared\n");
#endif
#ifdef LAB_WEAK_TABLE
    REQUIRE(weak_factory_control());
    say("ROOTINIT weak table duplicate and equal 1, collision 2, released 0\n");
#endif
#ifdef LAB_AUTO_INIT
    REQUIRE(lab_test_auto_init());
    say("ROOTINIT local +initialize parent then child once, 3 allocations released\n");
#endif
#ifdef LAB_CONTROLLER_LIFETIME
    REQUIRE(lab_test_ui_lifetime());
    say("ROOTINIT local initiation inline 1, queued 1, weak zero before both, live rejected\n");
#endif
    lab_start_controller_class=lab_proxy_class("UIViewController");
    lab_start_view_class=lab_proxy_class("UIView");
#ifdef LAB_WEAK_TABLE
    REQUIRE(root_init_stop(lab_start_controller_class,lab_proxy_class("SBHomeScreenViewController"),
                           "UIViewController",NULL));
    say("ROOTINIT UIViewController base returned, table retained after pool, member 1 then 0\n");
#else
    REQUIRE(root_init_stop(lab_start_controller_class,lab_proxy_class("SBHomeScreenViewController"),
                           "UIViewController",lab_ca_start_controller));
#ifdef LAB_TEARDOWN
    say("ROOTINIT UIViewController registered, before +[NSHashTable weakObjectsHashTable]\n");
#else
    say("ROOTINIT UIViewController +initialize stopped before _class_setCustomDeallocInitiation\n");
#endif
#endif
    REQUIRE(root_init_stop(lab_start_view_class,lab_proxy_class("SBHomeScreenView"),
                           "UIView",lab_ca_start_view));
#ifdef LAB_TEARDOWN
    REQUIRE(!lab_class_has_dealloc(responder));
#ifdef LAB_EXTENDED_SRGB
#ifdef LAB_ANIMATION_REGISTRY
    REQUIRE(animation_finish());
#endif
    REQUIRE(colour_finish());
    say("ROOTINIT UIView registered, extended sRGB name from UIKit prefix\n");
#ifdef LAB_COLOUR_STORE
    say("ROOTINIT interpreted UIView store, missing name and duplicate store rejected\n");
    say("ROOTINIT separate drawLayer reader, wrong slot rejected, fill and stroke share identity\n");
#endif
#ifdef LAB_ANIMATION_REGISTRY
    say("ROOTINIT AnimationKit metadata, UIKit definition and 3 protocol requirements matched\n");
    say("ROOTINIT guest first definition stable, invalid bindings rejected, Swift table unresolved\n");
#endif
    say("ROOTINIT guest extended sRGB 6 conversions, signed round trips, knees, failures rejected\n");
    say("ROOTINIT guest colour owner released once, UIView initialization incomplete\n");
#else
    say("ROOTINIT UIView registered, before CGColorSpaceCreateWithName extended sRGB\n");
#endif
#else
    say("ROOTINIT UIView +initialize stopped before _class_setCustomDeallocInitiation\n");
#endif
#ifdef LAB_TRAIT_LOOKUP
    REQUIRE(init_queries==3 && lab_live_instances()==live);
#else
    REQUIRE(init_queries==2 && lab_live_instances()==live);
#endif
#ifdef LAB_AUTO_INIT
    REQUIRE(!lab_init_order(lab_start_view_class) && !lab_init_order(lab_proxy_class("SBHomeScreenView")));
#ifdef LAB_CONTROLLER_LIFETIME
#ifdef LAB_CONSTRUCT
    say("ROOTINIT dealloc preflight refused before storage, init calls 0, releases 0, no owned view\n");
#else
    say("ROOTINIT allocation refused before SBHomeScreenViewController dealloc, UIKit init unbound, no owned view\n");
#endif
#else
    say("ROOTINIT allocation refused, unbound UIViewController -init and _objc_initiateDealloc, no owned view\n");
#endif
#else
    say("ROOTINIT blocked before SpringBoard allocation, no owned view\n");
#endif
    return 1;
}
