// Equivalent of _class_setCustomDeallocInitiation in the closed guest runtime.
// Use a side table. Neither the original cache nor the class metadata is writable
// through this API. Parent lookup covers subclasses registered before or after it.
static LabUnfair lifetime_lock;
static ClassRecord *custom_classes[3500+records];
static unsigned custom_count;
static bool inherits_custom(ClassRecord *cls) {
    for(;cls;cls=class_getSuperclass(cls))
        for(unsigned i=0;i<custom_count;i++) if(custom_classes[i]==cls) return true;
    return false;
}
bool lab_class_has_dealloc(ClassRecord *cls) {
    os_unfair_lock_lock(&lifetime_lock);
    bool result=inherits_custom(cls);
    os_unfair_lock_unlock(&lifetime_lock);
    return result;
}
void lab_register_dealloc(ClassRecord *cls) {
    if(!cls || class_isMetaClass(cls) || (!registered(cls) && !lab_proxy_key(cls)))
        __builtin_trap();
    os_unfair_lock_lock(&lifetime_lock);
    if(!inherits_custom(cls)) {
        if(custom_count>=sizeof(custom_classes)/sizeof(*custom_classes)) __builtin_trap();
        custom_classes[custom_count++]=cls;
    }
    os_unfair_lock_unlock(&lifetime_lock);
}
void lab_last_release(Counter *obj) {
    if(lab_class_has_dealloc(obj->isa)) {
        // No fallback for a missing method. The implementation owns the
        // subsequent dealloc send, which can happen after this call returns.
        objc_msgSend(obj,"_objc_initiateDealloc",0);
    } else if(!lab_proxy_key(obj->isa) && class_respondsToSelector(obj->isa,"dealloc")) {
        objc_msgSend(obj,"dealloc",0);
    } else {
        lab_dispose(obj);
    }
}

// Ordinary guest classes, registered using the same method lists as LabDouble.
// Only LabLifetime opts in. LabDelayed inherits and LabOrdinary stays unrelated.
static struct {
    Counter *weak,*pending;
    unsigned started,finished,subclass,failed;
} life;
static uintptr_t finish_life(void *value,const char *cmd,uintptr_t arg) {
    Counter *obj=value;
    if(lab_retain_count(obj) || life.weak || strcmp(cmd,"dealloc")) life.failed++;
    life.finished++;
    lab_dispose(obj);
    return 0;
}
static uintptr_t finish_child(void *obj,const char *cmd,uintptr_t arg) {
    if(((Accumulator *)obj)->total!=71) life.failed++;
    life.subclass++;
    Super parent={obj,lifetime+1};
    return objc_msgSendSuper2(&parent,cmd,arg);
}
static uintptr_t begin_life(void *value,const char *cmd,uintptr_t arg) {
    Counter *obj=value;
    if(strcmp(cmd,"_objc_initiateDealloc") || lab_retain_count(obj) || life.pending ||
       life.weak || objc_loadWeakRetained(&life.weak)) life.failed++;
    life.started++;
    // Reentrancy must neither resurrect the receiver nor initiate a second time.
    objc_retain(obj);
    objc_release(obj);
    if(lab_retain_count(obj)) life.failed++;
    if(obj->isa==lifetime+1) life.pending=obj;
    else objc_msgSend(obj,"dealloc",0);
    return 0;
}
static void lifetime_classes(void) {
    for(unsigned i=0;i<3;i++) {
        const char *name=i==0?"LabLifetime":i==1?"LabDelayed":"LabOrdinary";
        record(24+2*i,lifetime+i,lifetime_meta+i,i==1?lifetime:&lab_root,name);
        record(25+2*i,lifetime_meta+i,&lab_meta,i==1?lifetime_meta:&lab_meta,name);
    }
    method(24,"_objc_initiateDealloc","v16@0:8",begin_life);
    method(24,"dealloc","v16@0:8",finish_life);
    method(26,"dealloc","v16@0:8",finish_child);
    method(28,"_objc_initiateDealloc","v16@0:8",begin_life);
    method(28,"dealloc","v16@0:8",finish_life);
}
static Counter *watched(ClassRecord *cls) {
    Counter *obj=objc_alloc_init(cls);
    if(!obj || obj->isa!=cls || life.weak || objc_storeWeak(&life.weak,obj)!=obj) __builtin_trap();
    return obj;
}
bool lab_test_dealloc(void) {
    ClassRecord *base=objc_getClass("LabLifetime"),*sub=objc_getClass("LabDelayed");
    ClassRecord *other=objc_getClass("LabOrdinary");
    if(!base || !sub || !other || custom_count || lab_class_has_dealloc(sub)) return false;
    objc_release(watched(base));
    if(life.started || life.finished!=1 || life.weak) return false;
    lab_register_dealloc(base);
    lab_register_dealloc(base);
    if(custom_count!=1 || !lab_class_has_dealloc(base) || !lab_class_has_dealloc(sub) ||
       lab_class_has_dealloc(other) || lab_class_has_dealloc(&lab_root)) return false;
    Counter *obj=watched(base);
    objc_retain(obj);
    objc_release(obj);
    if(life.weak!=obj || life.started || life.finished!=1) return false;
    objc_release(obj);
    if(life.started!=1 || life.finished!=2 || life.weak || life.pending) return false;
    obj=watched(sub);
    ((Accumulator *)obj)->total=71;
    objc_release(obj);
    if(life.pending!=obj || life.started!=2 || life.finished!=2 || life.weak) return false;
    void *pool=objc_autoreleasePoolPush();
    objc_autorelease(obj);
    objc_autoreleasePoolPop(pool);
    objc_release(obj);
    if(life.started!=2 || life.finished!=2 || life.subclass) return false;
    life.pending=NULL;
    objc_msgSend(obj,"dealloc",0);
    if(life.finished!=3 || life.subclass!=1) return false;
    objc_release(watched(other));
    return !life.failed && !life.pending && !life.weak && life.started==2 && life.finished==4;
}
