// Observe the real allocation entry. No instance method or cleanup message is
// legal on the nil path. An unexpected successful construction must be paired
// with normal release and must invalidate the saved stop expectation.
static int controller_attempt(ClassRecord *child) {
    unsigned before=lab_controller_preflight();
    unsigned live=lab_live_instances();
    Counter *raw=objc_alloc(child);
    if(raw) {
        Counter *result=(Counter *)objc_msgSend(raw,"init",0);
        // An init that returned nil already consumed its receiver.
        if(result) objc_release(result);
        return 0;
    }
    return lab_controller_preflight()==before+1 && lab_live_instances()==live;
}

// The first direct helper in -[SBHomeScreenViewController dealloc] takes
// a +1 weak load and returns it at +0. The caller then claims that result.
// Validate the real field separately from the lifetime of its referent.
bool lab_scene_read(const LabIvar *field,Counter **slot,Counter **out) {
    ClassRecord *owner=lab_proxy_class("SBHomeScreenViewController");
    if(!slot || !out || out==slot || !field || !lab_valid_ivar(field) ||
       field!=class_getInstanceVariable(owner,"_windowScene") ||
       field->key!=lab_proxy_key(owner) || field->offset!=1104 || field->width!=sizeof(*slot) ||
       strcmp(field->types,"@\"SBWindowScene\"")) return false;
    *out=objc_autoreleaseReturnValue(objc_loadWeakRetained(slot));
    return true;
}

#ifdef LAB_SCENE_ASSISTANT
static int assistant_dependency(Counter *scene) {
    ClassRecord *cls=lab_proxy_class("SBWindowSceneContext");
    ClassRecord *value=lab_proxy_class("SBAssistantSceneController");
    ClassRecord *delegate=lab_proxy_class("SBAbstractWindowSceneDelegate");
    const char *get="assistantController", *set="setAssistantController:";
    REQUIRE(cls && value && delegate && lab_proxy_bound(cls,get) && lab_proxy_bound(cls,set));
    REQUIRE(!lab_proxy_bound(scene->isa,set) && !lab_proxy_bound(delegate,"init"));
#ifdef LAB_DELEGATE_CONTEXT
    REQUIRE(delegate_context_stop(delegate));
#endif
    REQUIRE(!objc_alloc_init(delegate));
    uintptr_t result=1;
    REQUIRE(lab_proxy_send(scene,scene->isa,get,0,&result)==LAB_DELEGATE_REQUIRED && !result);
    Counter *context=objc_alloc_init(cls),*weak=NULL;
    REQUIRE(context && lab_check_delegate(context)==LAB_DELEGATE_REQUIRED);
    REQUIRE(lab_proxy_send(context,cls,get,0,&result)==LAB_BOUND && !result);
    REQUIRE(lab_proxy_send(context,cls,set,(uintptr_t)cls,&result)==LAB_METADATA);
    REQUIRE(!objc_msgSend(context,get,0));
    // These are guest proxies for identity and weak lifetime only. No
    // assistant service is started and no delegate is injected into a scene.
    Counter *a=objc_alloc_init(value), *b=objc_alloc_init(value), *c=objc_alloc_init(value);
    REQUIRE(a && b && c && objc_storeWeak(&weak,a)==a);
    objc_msgSend(context,set,(uintptr_t)a);
    REQUIRE(lab_retain_count(a)==2);
    objc_release(a);
    REQUIRE(weak==a && objc_msgSend(context,get,0)==(uintptr_t)a);
    objc_msgSend(context,set,(uintptr_t)a);
    REQUIRE(weak==a && objc_msgSend(context,get,0)==(uintptr_t)a && lab_retain_count(a)==1);
    objc_msgSend(context,set,(uintptr_t)b);
    REQUIRE(!weak && objc_storeWeak(&weak,b)==b);
    objc_release(b);
    REQUIRE(weak==b && objc_msgSend(context,get,0)==(uintptr_t)b && lab_retain_count(b)==1);
    objc_msgSend(context,set,0);
    REQUIRE(!weak && !objc_msgSend(context,get,0));
    REQUIRE(objc_storeWeak(&weak,c)==c);
    objc_msgSend(context,set,(uintptr_t)c);
    objc_release(c);
    REQUIRE(weak==c && lab_retain_count(c)==1);
    objc_release(context);
    REQUIRE(!weak);
    objc_destroyWeak(&weak);
    return 1;
}
#endif

static int scene_dependency(ClassRecord *child) {
    unsigned live=lab_live_instances();
    ClassRecord *scene=lab_proxy_class("SBWindowScene");
    const LabIvar *field=class_getInstanceVariable(child,"_windowScene");
    const LabIvar *other=class_getInstanceVariable(child,"_appearanceController");
    REQUIRE(scene && field && other && other->width==field->width);
    REQUIRE(lab_method_address(lab_proxy_key(scene),"assistantController")==0x224af9254ULL);
    // A registered weak slot with an actual guest scene proxy, never a
    // synthetic controller buffer or an invented controller-to-scene edge.
    Counter *slot=NULL,*value=NULL,*obj=objc_alloc_init(scene);
    REQUIRE(obj && lab_initialized(obj) && object_getClass(obj)==scene);
    REQUIRE(objc_storeWeak(&slot,obj)==obj && lab_retain_count(obj)==1);
    void *pool=objc_autoreleasePoolPush();
    REQUIRE(!lab_scene_read(other,&slot,&value) && !value && !lab_scene_read(field,&slot,&slot));
    REQUIRE(lab_retain_count(obj)==1 && lab_scene_read(field,&slot,&value));
    REQUIRE(value==obj && lab_retain_count(obj)==2);
    unsigned prior=claimed;
    Counter *held=objc_claimAutoreleasedReturnValue(value);
    REQUIRE(held==obj && lab_retain_count(held)==3 && claimed==prior+1 && !scene_claims);
    scene_claims=claimed-prior;
    objc_release(obj);
    objc_autoreleasePoolPop(pool);
    REQUIRE(slot==held && lab_retain_count(held)==1);
    // Perform the first subsequent checked message on the live scene.
#ifdef LAB_SCENE_ASSISTANT
    REQUIRE(assistant_dependency(held));
#else
    // Metadata discovery is not an implementation or a nil return.
    uintptr_t result=1;
    REQUIRE(lab_proxy_send(held,scene,"assistantController",0,&result)==LAB_METADATA && !result);
#endif
    objc_release(held);
    REQUIRE(!slot && lab_live_instances()==live);
    REQUIRE(lab_scene_read(field,&slot,&value) && !value);
    objc_destroyWeak(&slot);
    say("ROOTINIT scene weak offset 1104, wrong field rejected, zeroed nil, claim 1 then released\n");
#ifdef LAB_SCENE_ASSISTANT
    say("ROOTINIT context strong assistant identity, replace, clear, drop and weak zero\n");
    say("ROOTINIT scene needs SBAbstractWindowSceneDelegate, absent and wrong type rejected, init unbound\n");
#ifdef LAB_DELEGATE_CONTEXT
    say("ROOTINIT SBApp 2360 empty then stable partial record, invalid inputs rejected, delegate init not entered\n");
#endif
#else
    say("ROOTINIT nonnil SBWindowScene assistantController metadata only\n");
#endif
    return 1;
}
