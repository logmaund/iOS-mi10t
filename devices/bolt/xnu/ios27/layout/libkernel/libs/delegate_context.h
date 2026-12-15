// Inspect the existing launch fixture by identity only. There is deliberately
// no result that hands the record to an Objective-C client as a controller.
enum DelegateSource { NoPrincipal, InvalidSource, EmptySlot, PartialRecord };
static const LabIvar *principal_slot(void) {
    return class_getInstanceVariable(lab_proxy_class("SpringBoard"),"_applicationController");
}
enum DelegateSource lab_delegate_source(Counter *app,const LabIvar *field) {
    if(!app) return NoPrincipal;
    if(app!=lab_ev_app || !ev.initialized || !ev.refs ||
       object_getClass(app)!=kit.principal || kit.principal!=lab_proxy_class("SpringBoard") ||
       !field || field!=principal_slot() || !lab_valid_ivar(field) ||
       field->key!=lab_proxy_key(kit.principal) || field->offset!=2360 ||
       field->width!=sizeof(void *) || class_getInstanceSize(kit.principal)!=2384 ||
       strcmp(field->types,"@\"SBApplicationController\"")) return InvalidSource;
    // lab_dp_apps is the existing borrowed slot reader. Never retain the
    // simulated launch storage, send to it, or expose it via a new binding.
    void *record=lab_dp_apps(app);
    if(!record) return EmptySlot;
    if(record!=st.app || lab_instance_refs((Counter *)record)) return InvalidSource;
    return PartialRecord;
}
static int delegate_before_launch(Counter *app) {
    const LabIvar *slot=principal_slot();
    const LabIvar *other=class_getInstanceVariable(lab_proxy_class("SBAbstractWindowSceneDelegate"),
                                                  "_applicationController");
    REQUIRE(slot && other && other->offset==56 && !strcmp(slot->types,other->types));
    REQUIRE(lab_method_address(lab_proxy_key(kit.principal),"applicationController")==0x224ac40fcULL);
    REQUIRE(lab_delegate_source(NULL,slot)==NoPrincipal);
    REQUIRE(lab_delegate_source((Counter *)kit.principal,slot)==InvalidSource);
    REQUIRE(lab_delegate_source(app,other)==InvalidSource);
    REQUIRE(lab_delegate_source(app,slot)==EmptySlot);
    return 1;
}
static int delegate_after_launch(Counter *app) {
    unsigned refs=ev.refs;
    const LabIvar *slot=principal_slot();
    REQUIRE(lab_delegate_source(app,slot)==PartialRecord);
    REQUIRE(lab_delegate_source(app,slot)==PartialRecord && refs==ev.refs);
    return 1;
}
static int delegate_context_stop(ClassRecord *delegate) {
    REQUIRE(lab_ev_shared(kit.principal)==lab_ev_app);
    REQUIRE(lab_delegate_source(lab_ev_app,principal_slot())==PartialRecord);
    REQUIRE(lab_method_address(lab_proxy_key(delegate),"init")==0x224ddb8a4ULL);
    REQUIRE(!lab_instance_eligible(delegate) && !lab_proxy_bound(delegate,"init"));
    return 1;
}
