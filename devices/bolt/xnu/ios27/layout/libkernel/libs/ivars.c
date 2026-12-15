// Project adapters for a small set of checked 24A446 layouts. Numeric
// cache addresses are never used as receiver addresses or callable targets.
#include "objc_runtime.h"
#include "byte_strings.h"

const LabIvar *class_getInstanceVariable(ClassRecord *cls,const char *name) {
    return lab_find_ivar(lab_proxy_key(cls),name);
}
const char *ivar_getName(const LabIvar *v) { return lab_valid_ivar(v)?v->name:NULL; }
const char *ivar_getTypeEncoding(const LabIvar *v) { return lab_valid_ivar(v)?v->types:NULL; }
ptrdiff_t ivar_getOffset(const LabIvar *v) { return lab_valid_ivar(v)?(ptrdiff_t)v->offset:-1; }

static void *field_address(Counter *obj,const LabIvar *v,unsigned access) {
    if(!lab_valid_ivar(v) || v->access!=access || !lab_instance_refs(obj)) return NULL;
    uint32_t k=lab_proxy_key(obj->isa),size=lab_instance_bytes(k);
    if(v->offset<sizeof(void *) || v->offset>size || v->width>size-v->offset) return NULL;
    for(;k;k=lab_table_parent(k))
        if(k==v->key) return (uint8_t *)obj+v->offset;
    return NULL;
}
bool lab_scalar(Counter *obj,const LabIvar *v,const char *type,void *buf,size_t n,bool write) {
    void *address=field_address(obj,v,FieldScalar);
    if(!address || !buf || !type || n!=v->width || strcmp(type,v->types)) return false;
    if(write) memcpy(address,buf,n);
    else memcpy(buf,address,n);
    return true;
}
Counter *object_getIvar(Counter *obj,const LabIvar *v) {
    Counter *value=NULL;
    void *p=field_address(obj,v,FieldStrong);
    if(p) memcpy(&value,p,sizeof(value));
    return value;
}
// Receivers are confined to their client thread. Retain before replacing to
// support self-assignment and release the previous owner outside the lock.
bool lab_store_object(Counter *obj,const LabIvar *v,Counter *value) {
    void *p=field_address(obj,v,FieldStrong);
    if(!p || (value && (!lab_instance_refs(value) || value==obj))) return false;
    Counter *old;
    memcpy(&old,p,sizeof(old));
    objc_retain(value);
    memcpy(p,&value,sizeof(value));
    objc_release(old);
    return true;
}
void object_setIvar(Counter *obj,const LabIvar *v,Counter *value) {
    (void)lab_store_object(obj,v,value);
}
void lab_drop_fields(Counter *obj) {
#ifdef LAB_SCENE_ASSISTANT
    lab_drop_assistant(obj);
#endif
    // The ownership slot has already been retired. Only the two validated
    // layouts have a strong field, at byte eight, and no other owned data.
    const LabIvar *v=class_getInstanceVariable(obj->isa,"_mutatable");
    if(v && v->access==FieldStrong) {
        Counter *old;
        memcpy(&old,(uint8_t *)obj+v->offset,sizeof(old));
        objc_release(old);
    }
}

#define EVENT "SBContinuitySessionSystemEvent"
#define ELEMENT "SBSwitcherAccessoryLayoutElement"
#define TIMER "SBIdleTimerConfigurationDisablesTimerSetting"
#define VECTOR "SBDeviceMotionVector"
#define CTX "SBSAAbstractDictionaryBackedContextMutator"
#define PREFS "SBSAAbstractDictionaryBackedPreferencesMutator"
#define SB_IMAGE "/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard"
#define IS(s,t) (!strcmp(m->selector,s) && !strcmp(m->types,t))
enum FieldOp { Unknown, EventInit, ElementInit, TimerInit, StrongInit,
               GetType, GetPrecedence, GetStrong, VectorInit, X, Y, Z };
static enum FieldOp op(const LabMethod *m) {
    if((m->key&1) || strcmp(m->source,SB_IMAGE)) return Unknown;
    if(!strcmp(m->owner,EVENT)) {
        if(IS("initWithType:","@24@0:8q16")) return EventInit;
        if(IS("type","q16@0:8")) return GetType;
    }
    if(!strcmp(m->owner,ELEMENT)) {
        if(IS("initWithType:","@24@0:8Q16")) return ElementInit;
        if(IS("type","Q16@0:8")) return GetType;
    }
    if(!strcmp(m->owner,TIMER)) {
        if(IS("initWithPrecedence:","@24@0:8Q16")) return TimerInit;
        if(IS("precedence","Q16@0:8")) return GetPrecedence;
    }
    if(!strcmp(m->owner,CTX) || !strcmp(m->owner,PREFS)) {
        if(IS("initWithMutatableInstance:","@24@0:8@16")) return StrongInit;
        if(IS("mutatable","@16@0:8")) return GetStrong;
    }
    if(!strcmp(m->owner,VECTOR)) {
        if(IS("initWithX:y:z:","@40@0:8d16d24d32")) return VectorInit;
        if(IS("x","d16@0:8")) return X;
        if(IS("y","d16@0:8")) return Y;
        if(IS("z","d16@0:8")) return Z;
    }
    return Unknown;
}
bool lab_field_bound(const LabMethod *m) { return op(m)!=Unknown; }
bool lab_designated(uint32_t k) {
    LabMethod m;
    if(lab_table_find(k,"initWithType:",&m) && m.key==k && op(&m)==EventInit) return true;
    return lab_table_find(k,"initWithX:y:z:",&m) && m.key==k && op(&m)==VectorInit;
}
static bool begin(Counter *obj,const LabMethod *m) {
    // The six adapters all have a direct NSObject parent in this cache.
    ClassRecord *cls=obj->isa;
    if(cls->parent!=lab_proxy_class("NSObject") || lab_proxy_key(cls)!=m->key) return false;
    Super s={(ClassRecord *)obj,cls};
    return objc_msgSendSuper2(&s,"init",0)==(uintptr_t)obj;
}
int lab_field_send(Counter *obj,const LabMethod *m,uintptr_t value,uintptr_t *out) {
    enum FieldOp action=op(m);
    if(!lab_instance_refs(obj) || action==Unknown || action>=VectorInit) return LAB_METADATA;
    bool init=action<=StrongInit;
    if(lab_initialized(obj)==init) return LAB_MISSING;
    const char *name=(action==StrongInit || action==GetStrong)?"_mutatable":
                     (action==TimerInit || action==GetPrecedence)?"_precedence":"_type";
    const LabIvar *v=class_getInstanceVariable(obj->isa,name);
    if(!v || v->key!=m->key) return LAB_METADATA;
    if(init && !begin(obj,m)) return LAB_BOUND; // nil consumes the receiver
    if(action==GetStrong) *out=(uintptr_t)object_getIvar(obj,v);
    else if(action==StrongInit) {
        if(!lab_store_object(obj,v,(Counter *)value)) { objc_release(obj); return LAB_BOUND; }
    } else {
        const char *type=!strcmp(m->owner,EVENT)?"q":"Q";
        if(!lab_scalar(obj,v,type,init?&value:out,sizeof(value),init)) {
            if(!init) return LAB_METADATA;
            objc_release(obj);
            return LAB_BOUND;
        }
    }
    if(init) *out=(uintptr_t)obj;
    return LAB_BOUND;
}

// Selector-specific entry points preserve d0-d2 for the three arguments
// and d0 for a double return. The general word path rejects these methods.
Counter *vector_init(Counter *,void *,double,double,double) __asm__("_objc_msgSend$initWithX:y:z:");
Counter *vector_init(Counter *obj,void *unused,double x,double y,double z) {
    LabMethod m;
    if(!lab_instance_refs(obj) || lab_initialized(obj) ||
       !lab_table_find(lab_proxy_key(obj->isa),"initWithX:y:z:",&m) ||
       op(&m)!=VectorInit || !begin(obj,&m)) return NULL;
    if(!lab_scalar(obj,class_getInstanceVariable(obj->isa,"_x"),"d",&x,8,true) ||
       !lab_scalar(obj,class_getInstanceVariable(obj->isa,"_y"),"d",&y,8,true) ||
       !lab_scalar(obj,class_getInstanceVariable(obj->isa,"_z"),"d",&z,8,true)) {
        objc_release(obj);
        return NULL;
    }
    return obj;
}
static double coordinate(Counter *obj,const char *sel,const char *field,enum FieldOp expected) {
    LabMethod m;
    double value=0;
    if(!lab_initialized(obj) || !lab_table_find(lab_proxy_key(obj->isa),sel,&m) ||
       op(&m)!=expected || !lab_scalar(obj,class_getInstanceVariable(obj->isa,field),"d",&value,8,false))
        return 0;
    return value;
}
#define COORD(fn,sel,kind) \
    double fn(Counter *,void *) __asm__("_objc_msgSend$" sel); \
    double fn(Counter *obj,void *unused) { return coordinate(obj,sel,"_" sel,kind); }
COORD(vector_x,"x",X)
COORD(vector_y,"y",Y)
COORD(vector_z,"z",Z)
#define WORD(fn,sel) \
    uintptr_t fn(void *,void *,uintptr_t) __asm__("_objc_msgSend$" sel); \
    uintptr_t fn(void *obj,void *unused,uintptr_t arg) { return objc_msgSend(obj,sel,arg); }
WORD(type_init,"initWithType:")
WORD(precedence_init,"initWithPrecedence:")
#define GET(fn,sel) \
    uintptr_t fn(void *,void *) __asm__("_objc_msgSend$" sel); \
    uintptr_t fn(void *obj,void *unused) { return objc_msgSend(obj,sel,0); }
GET(type_value,"type")
GET(precedence_value,"precedence")
