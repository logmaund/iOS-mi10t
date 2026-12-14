// Introspection for our three registered classes, their metaclasses and
// live, pool-owned instances. This fixture has no custom class/self overrides.
#define PUBLIC __attribute__((visibility("default")))
static ClassRecord *base_class;

static int registered_class(const void *obj) {
    return obj==base_class || obj==root || obj==child;
}
PUBLIC _Bool class_isMetaClass(ClassRecord *cls) {
    return cls && (cls==base_class->isa || cls==root->isa || cls==child->isa);
}
PUBLIC ClassRecord *object_getClass(void *obj) {
    if(!obj) return 0;
    if(registered_class(obj) || class_isMetaClass(obj)) return ((ClassRecord *)obj)->isa;
    Owner *slot=owner(obj);
    return slot ? slot->object->isa : 0;
}
PUBLIC ClassRecord *class_getSuperclass(ClassRecord *cls) {
    return registered_class(cls) || class_isMetaClass(cls) ? cls->parent : 0;
}
PUBLIC const char *class_getName(ClassRecord *cls) {
    return registered_class(cls) || class_isMetaClass(cls) ? cls->ro->name : "";
}
PUBLIC ClassRecord *objc_getClass(const char *name) {
    for(ClassRecord *cls=child;cls;cls=cls->parent)
        if(class_same(cls->ro->name,name)) return cls;
    return 0;
}
PUBLIC void *objc_opt_self(void *obj) {
    return object_getClass(obj) ? obj : 0;
}
PUBLIC ClassRecord *objc_opt_class(void *obj) {
    ClassRecord *isa=object_getClass(obj);
    return class_isMetaClass(isa) ? obj : isa;
}

// Dispatch the actual methods emitted by Clang. Keep the independent
// optimized queries above as a second way to observe each result.
static uintptr_t identity_message(void *receiver,const char *cmd,uintptr_t arg) {
    ClassRecord *cls=object_getClass(receiver);
    for(;cls;cls=cls->parent) {
        const RelativeMethod *m=lookup(cls,cmd);
        if(!m) continue;
        if(selector(m)!=cmd) break;
        if(class_same(cmd,"class") || class_same(cmd,"self")) {
            typedef void *(*Getter)(void *,const char *);
            return (uintptr_t)((Getter)relative(&m->imp))(receiver,cmd);
        }
        if(class_same(cmd,"isKindOfClass:")) {
            typedef _Bool (*Kind)(void *,const char *,ClassRecord *);
            return ((Kind)relative(&m->imp))(receiver,cmd,(ClassRecord *)arg);
        }
        break;
    }
    invalid++;
    return 0;
}
