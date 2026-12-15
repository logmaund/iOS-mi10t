// The checked dispatcher is also used by the construction probe. A scene
// without its required delegate must never look like a successful nil read.
enum SceneOp { NoSceneOp, DelegateRead, CheckedDelegate, SceneRead, ContextRead, ContextWrite };

static enum SceneOp scene_op(const LabMethod *m) {
    if(m->key&1) return NoSceneOp;
    bool get=!strcmp(m->types,"@16@0:8");
    if(get && !strcmp(m->owner,"UIScene") && !strcmp(m->selector,"delegate") &&
       !strcmp(m->source,"/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore"))
        return DelegateRead;
    if(strcmp(m->source,"/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard"))
        return NoSceneOp;
    if(get && !strcmp(m->owner,"SBWindowScene")) {
        if(!strcmp(m->selector,"_abstractWindowSceneDelegate")) return CheckedDelegate;
        if(!strcmp(m->selector,"assistantController")) return SceneRead;
    }
    if(!strcmp(m->owner,"SBWindowSceneContext")) {
        if(get && !strcmp(m->selector,"assistantController")) return ContextRead;
        if(!strcmp(m->types,"v24@0:8@16") && !strcmp(m->selector,"setAssistantController:"))
            return ContextWrite;
    }
    return NoSceneOp;
}

// Keep metadata-only fields closed to generic ivar writes. Only the verified
// setter owns a slot. Its destructor runs after the ownership table retires it.
static Counter **scene_slot(Counter *obj,bool delegate) {
    ClassRecord *owner=lab_proxy_class(delegate?"UIScene":"SBWindowSceneContext");
    const LabIvar *v=class_getInstanceVariable(owner,delegate?"_delegate":"_assistantController");
    if(!owner || !v || !lab_valid_ivar(v) || v->key!=lab_proxy_key(owner) ||
       v->offset!=24 || v->width!=sizeof(Counter *) || v->access!=FieldReadOnly ||
       strcmp(v->types,delegate?"@\"<UISceneDelegate>\"":"@\"<SBAssistantSceneControlling>\"") ||
       lab_instance_bytes(lab_proxy_key(obj->isa))<v->offset+v->width) return NULL;
    for(ClassRecord *cls=obj->isa;cls;cls=cls->parent)
        if(cls==owner) return (Counter **)((uint8_t *)obj+v->offset);
    return NULL;
}
static void replace_assistant(Counter **slot,Counter *value) {
    Counter *old=*slot;
    *slot=objc_retain(value);
    objc_release(old);
}
void lab_drop_assistant(Counter *obj) {
    Counter **slot=scene_slot(obj,false);
    if(slot && *slot) replace_assistant(slot,NULL);
}

int lab_check_delegate(Counter *delegate) {
    if(!delegate) return LAB_DELEGATE_REQUIRED;
    if(!lab_instance_refs(delegate) || !lab_initialized(delegate)) return LAB_METADATA;
    ClassRecord *expected=lab_proxy_class("SBAbstractWindowSceneDelegate");
    uintptr_t valid;
    if(!expected || lab_proxy_send(delegate,object_getClass(delegate),"isKindOfClass:",
                                   (uintptr_t)expected,&valid)!=LAB_BOUND) return LAB_METADATA;
    return valid?LAB_BOUND:LAB_DELEGATE_REQUIRED;
}
int lab_scene_send(Counter *obj,const LabMethod *m,uintptr_t arg,uintptr_t *out) {
    if(!lab_instance_refs(obj) || !lab_initialized(obj)) return LAB_METADATA;
    enum SceneOp op=scene_op(m);
    if(op==CheckedDelegate || op==SceneRead) {
        uintptr_t result;
        int status=lab_proxy_send(obj,object_getClass(obj),
            op==SceneRead?"_abstractWindowSceneDelegate":"delegate",0,&result);
        if(status!=LAB_BOUND) return status;
        Counter *delegate=(Counter *)result;
        if(op==CheckedDelegate) {
            status=lab_check_delegate(delegate);
            if(status==LAB_BOUND) *out=result;
            return status;
        }
        if(!delegate) return LAB_DELEGATE_REQUIRED;
        // Never invent a context. A real delegate must handle this send.
        objc_retain(delegate);
        status=lab_proxy_send(delegate,object_getClass(delegate),"assistantController",0,&result);
        Counter *value=status==LAB_BOUND?objc_retain((Counter *)result):NULL;
        objc_release(delegate);
        if(status==LAB_BOUND) *out=(uintptr_t)objc_autoreleaseReturnValue(value);
        return status;
    }
    Counter **slot=scene_slot(obj,op==DelegateRead);
    if(!slot) return LAB_METADATA;
    if(op==ContextWrite) {
        Counter *value=(Counter *)arg;
        if(value && (!lab_instance_refs(value) || !lab_initialized(value))) return LAB_METADATA;
        replace_assistant(slot,value);
    } else if(op==ContextRead) *out=(uintptr_t)*slot;
    else if(op==DelegateRead) *out=(uintptr_t)objc_autoreleaseReturnValue(objc_retain(*slot));
    else return LAB_METADATA;
    return LAB_BOUND;
}
