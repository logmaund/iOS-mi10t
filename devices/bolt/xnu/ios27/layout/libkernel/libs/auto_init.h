// Allocation-time +initialize for the closed guest runtime. The recursive
// lock serializes startup, including the local allocations made by UIKit.
// Never hold the object or reference-count locks across an initializer.
static LabRecursive class_lock;
static unsigned proxy_order[3501],local_order[records];
static unsigned proxy_serial,local_serial;

static unsigned *class_slot(ClassRecord *cls) {
    uint32_t k=lab_proxy_key(cls);
    if(k) return (k&1)?NULL:&proxy_order[k/2];
    if(!registered(cls) || !cls->ro) return NULL;
    return &local_order[cls->ro-info];
}
unsigned lab_init_order(ClassRecord *cls) {
    os_unfair_recursive_lock_lock_with_options(&class_lock,0);
    unsigned *slot=class_slot(cls);
    unsigned result=slot && *slot!=UINT32_MAX?*slot:0;
    os_unfair_recursive_lock_unlock(&class_lock);
    return result;
}
static bool invoke_initializer(ClassRecord *cls) {
    uint32_t k=lab_proxy_key(cls);
    if(!k) {
        if(class_getInstanceMethod(object_getClass(cls),"initialize"))
            objc_msgSend(cls,"initialize",0);
        return true;
    }
    LabMethod m;
    if(!lab_table_find(k+1,"initialize",&m) || !(m.key&1) ||
       strcmp(m.types,"v16@0:8")) return false;
    if(m.key==lab_proxy_key(lab_proxy_class("NSObject"))+1 &&
       !strcmp(m.source,"/usr/lib/libobjc.A.dylib")) return true;
    // Only this completely relocated implementation is callable. UIView
    // still has a partial diagnostic prefix and cannot be initialized.
    extern ClassRecord *lab_start_controller_class;
    extern void lab_ca_start_controller(ClassRecord *);
    if(!lab_start_controller_class ||
       m.key!=lab_proxy_key(lab_start_controller_class)+1 ||
       strcmp(m.owner,"UIViewController") ||
       strcmp(m.source,"/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore"))
        return false;
    lab_ca_start_controller(cls);
    return true;
}
static bool prepare_locked(ClassRecord *cls) {
    unsigned *slot=class_slot(cls);
    if(!slot) return false;
    if(*slot) return true; // Recursive entry by the initializing thread.
    ClassRecord *parent=class_getSuperclass(cls);
    if(parent && (!prepare_locked(parent) || *class_slot(parent)==UINT32_MAX)) return false;
    if(*slot) return true;
    *slot=UINT32_MAX;
    bool ok=invoke_initializer(cls);
    *slot=ok?(lab_proxy_key(cls)?++proxy_serial:++local_serial):0;
    return ok;
}
bool lab_prepare_class(ClassRecord *cls) {
    os_unfair_recursive_lock_lock_with_options(&class_lock,0);
    bool ok=prepare_locked(cls);
    os_unfair_recursive_lock_unlock(&class_lock);
    return ok;
}

// The child inherits the implementation. Each receiver must run it once,
// even though their method addresses are identical.
static unsigned starts;
static uintptr_t observe_start(void *receiver,const char *cmd,uintptr_t arg) {
    if(starts>=2 || receiver!=startup+starts || strcmp(cmd,"initialize") ||
       lab_init_order(receiver) || !lab_init_order(class_getSuperclass(receiver))) __builtin_trap();
    starts++;
    return 0;
}
static void startup_classes(void) {
    record(34,startup,startup_meta,&lab_root,"LabStartupBase");
    record(35,startup_meta,&lab_meta,&lab_meta,"LabStartupBase");
    record(36,startup+1,startup_meta+1,startup,"LabStartupChild");
    record(37,startup_meta+1,&lab_meta,startup_meta,"LabStartupChild");
    method(35,"initialize","v16@0:8",observe_start);
}
bool lab_test_auto_init(void) {
    ClassRecord *base=objc_getClass("LabStartupBase"),*sub=objc_getClass("LabStartupChild");
    if(!base || !sub || starts || lab_init_order(base) || lab_init_order(sub)) return false;
    Counter *a=objc_alloc(sub);
    unsigned first=lab_init_order(base),second=lab_init_order(sub);
    if(!a || a->isa!=sub || starts!=2 || !first || second<=first) return false;
    Counter *b=objc_alloc(sub),*c=objc_alloc(base),*watch=NULL;
    if(!b || !c || a==b || b->isa!=sub || c->isa!=base || starts!=2 ||
       first!=lab_init_order(base) || second!=lab_init_order(sub) ||
       objc_storeWeak(&watch,a)!=a) return false;
    objc_release(c);
    objc_release(b);
    objc_release(a);
    return !watch && starts==2;
}
