// Independent class-start diagnostic. No controller, instance storage or
// ownership callbacks from the isolated geometry regression are used here.
ClassRecord *lab_start_controller_class,*lab_start_view_class;
extern ClassRecord *lab_ca_start_controller(ClassRecord *);
extern ClassRecord *lab_ca_start_view(ClassRecord *);
static unsigned init_queries;
ClassRecord *lab_init_class(ClassRecord *receiver) {
    init_queries++;
    return objc_opt_class(receiver);
}
static int root_init_stop(ClassRecord *base,ClassRecord *child,const char *owner,
                          ClassRecord *(*prefix)(ClassRecord *)) {
    LabMethod m;
    REQUIRE(base && child && class_getSuperclass(child)==base &&
            class_getSuperclass(base)==lab_proxy_class("UIResponder"));
    const char *ui="/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore";
    REQUIRE(lab_table_find(lab_proxy_key(object_getClass(child)),"initialize",&m) &&
            !strcmp(m.owner,owner) && !strcmp(m.source,ui) && !strcmp(m.types,"v16@0:8"));
    REQUIRE(lab_table_find(lab_proxy_key(child),"_objc_initiateDealloc",&m) &&
            !strcmp(m.source,ui) && !strcmp(m.owner,owner) && !lab_proxy_bound(child,"_objc_initiateDealloc"));
    uintptr_t result=1;
    REQUIRE(lab_proxy_send(base,object_getClass(base),"initialize",0,&result)==LAB_METADATA && !result);
    unsigned before=init_queries;
    // Only the original base-class path, stopping at the registration argument.
    REQUIRE(prefix(base)==base && init_queries==before+1);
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
    lab_start_controller_class=lab_proxy_class("UIViewController");
    lab_start_view_class=lab_proxy_class("UIView");
    REQUIRE(root_init_stop(lab_start_controller_class,lab_proxy_class("SBHomeScreenViewController"),
                           "UIViewController",lab_ca_start_controller));
    say("ROOTINIT UIViewController +initialize stopped before _class_setCustomDeallocInitiation\n");
    REQUIRE(root_init_stop(lab_start_view_class,lab_proxy_class("SBHomeScreenView"),
                           "UIView",lab_ca_start_view));
    say("ROOTINIT UIView +initialize stopped before _class_setCustomDeallocInitiation\n");
    REQUIRE(init_queries==2 && lab_live_instances()==live);
    say("ROOTINIT blocked before SpringBoard allocation, no owned view\n");
    return 1;
}
