// Only the weak-object, object-personality mode used by the pinned Foundation
// factory. Single guest thread, fixed capacity within the runtime's weak-slot pool.
static WeakTable *weak_table(void *value) {
    WeakTable *t=value;
    if(!t || t->header.isa!=&lab_weak_class || !t->initialized) __builtin_trap();
    return t;
}
Counter *lab_weak_alloc(ClassRecord *cls) {
    if(cls!=&lab_weak_class) __builtin_trap();
    return objc_alloc(cls);
}
Counter *lab_weak_init(WeakTable *t,void *cmd,uintptr_t options,uintptr_t capacity) {
    if(!t || t->header.isa!=&lab_weak_class || t->initialized ||
       options!=5 || capacity!=0) __builtin_trap();
    t->initialized=1;
    return &t->header;
}
Counter *lab_weak_autorelease(Counter *obj) {
    return objc_autorelease(&weak_table(obj)->header);
}
static uintptr_t weak_add(void *value,const char *cmd,uintptr_t arg) {
    WeakTable *t=weak_table(value);
    Counter *member=(Counter *)arg;
    if(!member) return 0;
    uintptr_t hash=objc_msgSend(member,"hash",0);
    Counter **vacant=NULL;
    // Zeroing weak references can punch holes anywhere in the probe chain.
    // Keep scanning after the first hole to find equal live entries.
    for(unsigned i=0;i<weak_capacity;i++) {
        Counter **slot=&t->slots[(hash+i)%weak_capacity];
        Counter *candidate=objc_loadWeakRetained(slot);
        if(!candidate) {
            if(!vacant) vacant=slot;
            continue;
        }
        bool equal=candidate==member || objc_msgSend(candidate,"isEqual:",arg);
        objc_release(candidate);
        if(equal) return 0;
    }
    if(!vacant || objc_storeWeak(vacant,member)!=member) __builtin_trap();
    return 0;
}
static uintptr_t weak_count(void *value,const char *cmd,uintptr_t arg) {
    WeakTable *t=weak_table(value);
    unsigned n=0;
    for(unsigned i=0;i<weak_capacity;i++) {
        Counter *member=objc_loadWeakRetained(&t->slots[i]);
        if(member) { n++; objc_release(member); }
    }
    return n;
}
static uintptr_t weak_dealloc(void *value,const char *cmd,uintptr_t arg) {
    WeakTable *t=weak_table(value);
    for(unsigned i=0;i<weak_capacity;i++) objc_destroyWeak(&t->slots[i]);
    lab_dispose(&t->header);
    return 0;
}
static uintptr_t key_equal(void *value,const char *cmd,uintptr_t arg) {
    return arg && object_getClass((void *)arg)==&weak_key &&
           ((Accumulator *)value)->total==((Accumulator *)arg)->total;
}
static void weak_classes(void) {
    record(30,&lab_weak_class,&weak_meta,&lab_root,"NSConcreteHashTable");
    record(31,&weak_meta,&lab_meta,&lab_meta,"NSConcreteHashTable");
    method(30,"addObject:","v24@0:8@16",weak_add);
    method(30,"count","Q16@0:8",weak_count);
    method(30,"dealloc","v16@0:8",weak_dealloc);
    record(32,&weak_key,&key_meta,&lab_root,"LabWeakKey");
    record(33,&key_meta,&lab_meta,&lab_meta,"LabWeakKey");
    method(32,"hash","Q16@0:8",total);
    method(32,"isEqual:","B24@0:8@16",key_equal);
}
static Counter *weak_sample(unsigned n) {
    Accumulator *obj=(Accumulator *)objc_alloc_init(&weak_key);
    if(!obj) __builtin_trap();
    obj->total=n;
    return &obj->header;
}
bool lab_weak_cases(Counter *t) {
    Counter *a=weak_sample(3),*equal=weak_sample(3),*other=weak_sample(11);
    if(objc_msgSend(t,"count",0)) return false;
    objc_msgSend(t,"addObject:",(uintptr_t)a);
    objc_msgSend(t,"addObject:",(uintptr_t)a);
    objc_msgSend(t,"addObject:",(uintptr_t)equal);
    if(objc_msgSend(t,"count",0)!=1 || lab_retain_count(a)!=1 || lab_retain_count(equal)!=1) return false;
    objc_msgSend(t,"addObject:",(uintptr_t)other);
    if(objc_msgSend(t,"count",0)!=2 || lab_retain_count(other)!=1) return false;
    objc_release(a);
    if(objc_msgSend(t,"count",0)!=1) return false;
    objc_msgSend(t,"addObject:",(uintptr_t)other);
    if(objc_msgSend(t,"count",0)!=1) return false;
    objc_msgSend(t,"addObject:",(uintptr_t)equal);
    if(objc_msgSend(t,"count",0)!=2) return false;
    objc_release(other);
    if(objc_msgSend(t,"count",0)!=1) return false;
    objc_release(equal);
    return !objc_msgSend(t,"count",0);
}
