// These entry points call the linked, byte-checked leaf copies only.
// No address from the shared cache is converted to a function pointer.
#include "objc_runtime.h"
#include "byte_strings.h"

int lab_property_eligible(uint32_t key) {
    return lab_instance_eligible(lab_proxy_class(lab_table_name(key)));
}
const LabProperty *class_getProperty(ClassRecord *cls,const char *name) {
    if(!name || !*name) return NULL;
    for(uint32_t k=lab_proxy_key(cls);k && !(k&1);k=lab_table_parent(k))
        for(uint32_t i=0;i<property_count;i++)
            if(properties[i].field->key==k && !strcmp(properties[i].name,name)) return properties+i;
    return NULL;
}
const char *property_getName(const LabProperty *p) { return p?p->name:NULL; }
const char *property_getAttributes(const LabProperty *p) { return p?p->attributes:NULL; }

static const LabProperty *resolve(const LabMethod *m,bool *store) {
    for(uint32_t i=0;i<property_count;i++) {
        const LabProperty *p=properties+i;
        if(p->field->key!=m->key) continue;
        if(p->get.table==m->table && p->get.entry==m->entry) {
            *store=false;
            return p;
        }
        if(p->set.table && p->set.table==m->table && p->set.entry==m->entry) {
            *store=true;
            return p;
        }
    }
    return NULL;
}
bool lab_property_bound(const LabMethod *m) {
    bool store;
    return resolve(m,&store)!=NULL;
}
static const uint32_t *target(Counter *obj,const LabProperty *p,bool store) {
    if(!lab_initialized(obj)) return NULL;
    const LabIvar *v=p->field;
    uint32_t key=lab_proxy_key(obj->isa),size=lab_instance_bytes(key);
    if(v->offset>size || v->width>size-v->offset || lab_find_ivar(key,v->name)!=v) return NULL;
    return property_bodies+2*(p->first+store);
}
typedef uintptr_t (*Read)(Counter *,const char *);
typedef void (*Write)(Counter *,const char *,uintptr_t);
typedef double (*ReadFP)(Counter *,const char *);
typedef void (*WriteFP)(Counter *,const char *,double);
#define BODY(t) ((t)ptrauth_sign_unauthenticated(code,ptrauth_key_function_pointer,0))

int lab_property_send(Counter *obj,const LabMethod *m,uintptr_t arg,uintptr_t *out) {
    bool store;
    const LabProperty *p=resolve(m,&store);
    if(!p || *p->field->types=='d') return LAB_METADATA;
    const uint32_t *code=target(obj,p,store);
    if(!code || (store && *p->field->types=='B' && arg>1)) return LAB_MISSING;
    if(store) BODY(Write)(obj,m->selector,arg);
    else *out=BODY(Read)(obj,m->selector);
    return LAB_BOUND;
}
bool lab_property_double(Counter *obj,const char *sel,bool write,double *value) {
    bool store;
    LabMethod m;
    if(!value || !lab_initialized(obj) || !lab_table_find(lab_proxy_key(obj->isa),sel,&m)) return false;
    const LabProperty *p=resolve(&m,&store);
    if(!p || store!=write || *p->field->types!='d') return false;
    const uint32_t *code=target(obj,p,store);
    if(!code) return false;
    if(store) BODY(WriteFP)(obj,m.selector,*value);
    else *value=BODY(ReadFP)(obj,m.selector);
    return true;
}

#define GET(fn,sel) \
    uintptr_t fn(void *,void *) __asm__("_objc_msgSend$" sel); \
    uintptr_t fn(void *obj,void *unused) { return objc_msgSend(obj,sel,0); }
#define PUT(fn,sel) \
    void fn(void *,void *,uintptr_t) __asm__("_objc_msgSend$" sel); \
    void fn(void *obj,void *unused,uintptr_t arg) { objc_msgSend(obj,sel,arg); }
GET(history_count,"count")
PUT(set_history_count,"setCount:")
GET(app_count,"failedAutoLaunchCountForVOIP")
PUT(set_app_count,"setFailedAutoLaunchCountForVOIP:")
GET(app_restoring,"isRestoringIcon")
void set_restoring(void *,void *,bool) __asm__("_objc_msgSend$setRestoringIcon:");
void set_restoring(void *obj,void *unused,bool flag) { objc_msgSend(obj,"setRestoringIcon:",flag); }
double heartbeat(Counter *,void *) __asm__("_objc_msgSend$heartbeatInterval");
double heartbeat(Counter *obj,void *unused) {
    double d=0;
    if(obj && !lab_property_double(obj,"heartbeatInterval",false,&d)) __builtin_trap();
    return d;
}
void set_heartbeat(Counter *,void *,double) __asm__("_objc_msgSend$setHeartbeatInterval:");
void set_heartbeat(Counter *obj,void *unused,double d) {
    if(obj && !lab_property_double(obj,"setHeartbeatInterval:",true,&d)) __builtin_trap();
}
