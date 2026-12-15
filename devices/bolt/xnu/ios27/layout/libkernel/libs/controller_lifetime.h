// Guest equivalent of the pinned UIKit 24A446 initiation method. The actual
// receiver must support its own final -dealloc, including any override.
extern int lab_on_initial_thread(void);
extern int lab_lang_pending(void);
extern void lab_lang_pump(void);
extern void lab_ui_enqueue_dealloc(Counter *);
extern void lab_ui_release_on_worker(Counter *);

static uint16_t *ui_flags(Counter *obj) {
    ClassRecord *cls=object_getClass(obj);
    if(!cls || class_getInstanceSize(cls)<388) return NULL;
    if(cls!=&ui_test) {
        const LabIvar *v=class_getInstanceVariable(cls,"_viewControllerFlags");
        if(!v || v->offset!=376 || v->width!=12 ||
           v->key!=lab_proxy_key(lab_proxy_class("UIViewController"))) return NULL;
    }
    return (uint16_t *)((unsigned char *)obj+376+8);
}
bool lab_ui_initiate(Counter *obj) {
    if(!obj || lab_class_record(obj) || lab_proxy_key(obj) ||
       !lab_class_has_dealloc(obj->isa) || !class_respondsToSelector(obj->isa,"dealloc") ||
       (lab_proxy_key(obj->isa) && !lab_instance_refs(obj)) || lab_retain_count(obj)) return false;
    uint16_t *flags=ui_flags(obj);
    if(!flags || (*flags&0x80)) return false;
    *flags|=0x80;
    if(lab_on_initial_thread()) objc_msgSend(obj,"dealloc",0);
    else lab_ui_enqueue_dealloc(obj);
    return true;
}

// A locally registered receiver owns its destructor. Its storage includes
// the flag field but no controller instance or controller ownership edge.
static Counter *ui_watch;
static unsigned ui_started,ui_finished;
static uintptr_t ui_begin(void *ptr,const char *cmd,uintptr_t arg) {
    if(strcmp(cmd,"_objc_initiateDealloc") || ui_watch || !ptr) __builtin_trap();
    ui_started++;
    if(!lab_ui_initiate(ptr)) __builtin_trap();
    return 0;
}
static uintptr_t ui_end(void *ptr,const char *cmd,uintptr_t arg) {
    Counter *obj=ptr;
    if(strcmp(cmd,"dealloc") || !lab_on_initial_thread() || ui_watch ||
       lab_retain_count(obj) || *ui_flags(obj)!=0x51d3 || ui_started!=ui_finished+1)
        __builtin_trap();
    ui_finished++;
    lab_dispose(obj);
    return 0;
}
static void ui_lifetime_classes(void) {
    record(38,&ui_test,&ui_meta,&lab_root,"LabUIFinalizer");
    record(39,&ui_meta,&lab_meta,&lab_meta,"LabUIFinalizer");
    method(38,"_objc_initiateDealloc","v16@0:8",ui_begin);
    method(38,"dealloc","v16@0:8",ui_end);
}
bool lab_test_ui_lifetime(void) {
    if(!lab_on_initial_thread() || lab_lang_pending() || ui_started || ui_finished) return false;
    lab_register_dealloc(&ui_test);
    for(unsigned i=0;i<2;i++) {
        Counter *obj=objc_alloc_init(&ui_test);
        if(!obj || !ui_flags(obj) || objc_storeWeak(&ui_watch,obj)!=obj) return false;
        *ui_flags(obj)=0x5153;
        if(lab_ui_initiate(obj) || *ui_flags(obj)!=0x5153 || ui_watch!=obj) return false;
        if(!i) objc_release(obj);
        else {
            lab_ui_release_on_worker(obj);
            if(ui_watch || ui_started!=2 || ui_finished!=1 || !lab_lang_pending() ||
               lab_ui_initiate(obj) || *ui_flags(obj)!=0x51d3) return false;
            lab_lang_pump();
        }
        if(ui_watch || ui_started!=i+1 || ui_finished!=i+1 || lab_lang_pending()) return false;
    }
    return true;
}
