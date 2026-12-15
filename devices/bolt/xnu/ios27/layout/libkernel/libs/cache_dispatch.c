// Bridge the two method encodings at the dispatcher, never by casting
// a shared-cache entry to the project's RelativeMethod representation.
#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"

static ClassRecord proxies[7002];
static uint32_t end_key;
uint32_t lab_proxy_key(const void *p) {
    uintptr_t off=(uintptr_t)p-(uintptr_t)proxies;
    if(off<2*sizeof(ClassRecord) || off>=end_key*sizeof(ClassRecord) ||
       off%sizeof(ClassRecord)) return 0;
    return off/sizeof(ClassRecord);
}
static ClassRecord *proxy(uint32_t k) {
    return k>=2 && k<end_key?proxies+k:NULL;
}
ClassRecord *lab_proxy_class(const char *name) {
    return proxy(lab_table_key(name));
}

enum Binding { None,
#ifdef LAB_CONTROLLER_LIFETIME
    Initiate,
#endif
    InstanceMethod, Self, Class, Superclass, Kind, Subclass, Responds, Instances, IsObject, IsView, NotView, Languages, PrivateLanguages };
#define OBJC_IMAGE "/usr/lib/libobjc.A.dylib"
#define UI_IMAGE "/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore"
#define CF_IMAGE "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation"
static enum Binding binding(const LabMethod *m) {
#ifdef LAB_CONTROLLER_LIFETIME
    if(!(m->key&1) && !strcmp(m->source,UI_IMAGE) && !strcmp(m->owner,"UIViewController") &&
       !strcmp(m->selector,"_objc_initiateDealloc") && !strcmp(m->types,"v16@0:8"))
        return Initiate;
#endif
    if(!strcmp(m->source,UI_IMAGE) && !strcmp(m->selector,"__isKindOfUIView") &&
       !(m->key&1) && !strcmp(m->types,"B16@0:8")) {
        if(!strcmp(m->owner,"UIView")) return IsView;
        if(!strcmp(m->owner,"NSObject")) return NotView;
    }
#ifdef LAB_LANGUAGE
    if((m->key&1) && !strcmp(m->owner,"NSLocale") && !strcmp(m->types,"@16@0:8")) {
        if(!strcmp(m->source,CF_IMAGE) && !strcmp(m->selector,"preferredLanguages")) return Languages;
        if(!strcmp(m->source,"/System/Library/Frameworks/Foundation.framework/Foundation") &&
           !strcmp(m->selector,"_preferredLanguages")) return PrivateLanguages;
    }
#endif
    if(strcmp(m->owner,"NSObject")) return None;
    if(!strcmp(m->source,CF_IMAGE) && !(m->key&1) &&
       !strcmp(m->selector,"isNSObject__") && !strcmp(m->types,"B16@0:8")) return IsObject;
    if(strcmp(m->source,OBJC_IMAGE)) return None;
#ifdef LAB_TRAIT_LOOKUP
    if((m->key&1) && !strcmp(m->selector,"instanceMethodForSelector:") &&
       !strcmp(m->types,"^?24@0:8:16")) return InstanceMethod;
#endif
    if(!strcmp(m->types,"#16@0:8")) {
        if(!strcmp(m->selector,"class")) return Class;
        if(!strcmp(m->selector,"superclass")) return Superclass;
    }
    if(!strcmp(m->selector,"self") && !strcmp(m->types,"@16@0:8")) return Self;
    if(!strcmp(m->types,"B24@0:8#16")) {
        if(!(m->key&1) && !strcmp(m->selector,"isKindOfClass:")) return Kind;
        if((m->key&1) && !strcmp(m->selector,"isSubclassOfClass:")) return Subclass;
    }
    if(!strcmp(m->types,"B24@0:8:16")) {
        if(!strcmp(m->selector,"respondsToSelector:")) return Responds;
        if((m->key&1) && !strcmp(m->selector,"instancesRespondToSelector:")) return Instances;
    }
    return None;
}
#ifdef LAB_SCENE_ASSISTANT
#include "scene_assistant.h"
#endif
bool lab_proxy_bound(ClassRecord *cls,const char *cmd) {
    LabMethod m;
    if(!lab_table_find(lab_proxy_key(cls),cmd,&m)) return false;
#ifdef LAB_INSTANCES
#ifdef LAB_SCENE_ASSISTANT
    if(scene_op(&m)!=NoSceneOp) return true;
#endif
    if(lab_instance_bound(cls,&m)) return true;
#endif
    return binding(&m)!=None;
}

// A checked send separates a missing method, a metadata-only hit and a
// legitimate zero result. Only explicit project adapters can produce a value.
int lab_proxy_send(void *obj,ClassRecord *start,const char *cmd,uintptr_t arg,uintptr_t *out) {
    if(!out) return LAB_MISSING;
    *out=0;
    uint32_t k=lab_proxy_key(start);
    if(!obj || !k) return LAB_MISSING;
    ClassRecord *actual=object_getClass(obj);
    uint32_t from=lab_proxy_key(actual);
    if(!from) return LAB_MISSING;
    while(from && from!=k) from=lab_table_parent(from);
    LabMethod m;
    if(!from || !lab_table_find(k,cmd,&m)) return LAB_MISSING;
    ClassRecord *cls=lab_proxy_key(obj)?obj:actual;
#ifdef LAB_SCENE_ASSISTANT
    if(scene_op(&m)!=NoSceneOp) return lab_scene_send(obj,&m,arg,out);
#endif
    switch(binding(&m)) {
#ifdef LAB_CONTROLLER_LIFETIME
    case Initiate:
        return lab_ui_initiate(obj)?LAB_BOUND:LAB_METADATA;
#endif
    case InstanceMethod:
#ifdef LAB_TRAIT_LOOKUP
        // Cache coordinates are for image lookup only. Never call them.
        if(!lab_proxy_key(obj) || class_isMetaClass(cls)) return LAB_MISSING;
        *out=lab_method_address(lab_proxy_key(cls),(const char *)arg);
        return *out?LAB_BOUND:LAB_MISSING;
#else
        return LAB_METADATA;
#endif
    case Self: *out=(uintptr_t)obj; break;
    case Class: *out=(uintptr_t)cls; break;
    case Superclass: *out=(uintptr_t)cls->parent; break;
    case Kind:
    case Subclass:
        for(;cls;cls=cls->parent) if(cls==(void *)arg) { *out=1; break; }
        break;
    case Responds: *out=lab_proxy_bound(actual,(const char *)arg); break;
    case Instances: *out=lab_proxy_bound(cls,(const char *)arg); break;
    case IsObject:
    case IsView: *out=1; break;
    case NotView: break;
    case Languages:
    case PrivateLanguages:
#ifdef LAB_LANGUAGE
        {
            extern uintptr_t lab_locale_method(void *,const char *,int);
            *out=lab_locale_method(obj,cmd,binding(&m)==PrivateLanguages);
            break;
        }
#else
        return LAB_METADATA;
#endif
    case None:
#ifdef LAB_INSTANCES
        return lab_instance_send(obj,actual,&m,arg,out);
#else
        return LAB_METADATA;
#endif
    }
    return LAB_BOUND;
}

#define CHECK(expr) do { if(!(expr)) { say("LIBKERNEL proxy failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
int lab_dispatch_test(void) {
    CHECK(!end_key && lab_table_count()==3050);
    end_key=2*(lab_table_count()+1);
    for(uint32_t i=2;i<end_key;i+=2) {
        uint32_t root=i;
        while(lab_table_parent(root)) root=lab_table_parent(root);
        proxies[i].isa=proxy(i+1);
        proxies[i+1].isa=proxy(root+1);
        proxies[i].parent=proxy(lab_table_parent(i));
        proxies[i+1].parent=proxy(lab_table_parent(i+1));
    }
    ClassRecord *root=lab_proxy_class("NSObject"),*icon=lab_proxy_class("SBIconController");
    ClassRecord *view=lab_proxy_class("UIView"),*sub=lab_proxy_class("SBIconView");
    CHECK(root && icon && view && sub && root!=&lab_root && !objc_getClass("SBIconController"));
    CHECK(!lab_proxy_class("UnknownClass"));
#ifndef LAB_INSTANCES
    CHECK(!objc_alloc(icon));
#endif
    Counter obj={icon,1},tile={sub,1};
    LabMethod hit;
    uint32_t ic=lab_proxy_key(icon),iv=lab_proxy_key(sub);
    CHECK(lab_table_find(ic,"description",&hit) && !strcmp(hit.owner,"SBIconController"));
    CHECK(lab_table_find(lab_table_parent(ic),"description",&hit) &&
          !strcmp(hit.owner,"NSObject") && !strcmp(hit.source,CF_IMAGE));
    CHECK(lab_table_find(lab_table_key("NSData"),"gzipInflate",&hit) &&
          !strcmp(hit.source,"/System/Library/Frameworks/SpriteKit.framework/SpriteKit"));
    CHECK(lab_table_find(iv,"applyStretchScale:",&hit) &&
          !strcmp(hit.source,"/System/Library/PrivateFrameworks/ControlCenterUI.framework/ControlCenterUI"));
    CHECK(lab_table_find(ic+1,"sharedInstance",&hit) && hit.key==ic+1);
    CHECK(!lab_table_find(ic,"sharedInstance",&hit) && !hit.key);
    CHECK(!lab_table_find(0,"class",&hit) && !lab_table_find(ic,NULL,&hit));
    CHECK(!lab_table_find(ic,"",&hit) && !lab_table_find(99999,"class",&hit));
    CHECK(!class_getMethodImplementation(icon,"description"));
    CHECK(!class_respondsToSelector(icon,"description"));
    CHECK(class_respondsToSelector(icon,"isNSObject__"));
    CHECK(!strcmp(object_getClassName(&obj),"SBIconController"));
    CHECK(class_isMetaClass(object_getClass(icon)) && class_getSuperclass(sub)==view);
    CHECK(objc_msgSend(&obj,sel_registerName("self"),0)==(uintptr_t)&obj);
    CHECK(objc_msgSend(&obj,"class",0)==(uintptr_t)icon);
    CHECK(objc_msgSend(icon,"class",0)==(uintptr_t)icon);
    CHECK(objc_msgSend(sub,"superclass",0)==(uintptr_t)view);
    CHECK(objc_msgSend(&tile,"superclass",0)==(uintptr_t)view);
    CHECK(objc_msgSend(&tile,"isKindOfClass:",(uintptr_t)root));
    CHECK(!objc_msgSend(&tile,"isKindOfClass:",(uintptr_t)icon));
    CHECK(objc_msgSend(sub,"isSubclassOfClass:",(uintptr_t)view));
    CHECK(objc_msgSend(&obj,"respondsToSelector:",(uintptr_t)"isNSObject__"));
    CHECK(objc_msgSend(sub,"instancesRespondToSelector:",(uintptr_t)"__isKindOfUIView"));
    CHECK(!objc_msgSend(icon,"respondsToSelector:",(uintptr_t)"sharedInstance"));
    CHECK(objc_msgSend(&obj,"isNSObject__",0) && !objc_msgSend(&obj,"__isKindOfUIView",0));
    CHECK(objc_msgSend(&tile,"__isKindOfUIView",0));
    Super s={(ClassRecord *)&tile,sub};
    CHECK(objc_msgSendSuper2(&s,"__isKindOfUIView",0));
    s.current=view;
    CHECK(!objc_msgSendSuper2(&s,"__isKindOfUIView",0));
    s=(Super){sub,object_getClass(sub)};
    CHECK(objc_msgSendSuper2(&s,"class",0)==(uintptr_t)sub);
    uintptr_t result=123;
    CHECK(lab_proxy_send(icon,object_getClass(icon),"sharedInstance",0,&result)==LAB_METADATA && !result);
    CHECK(lab_proxy_send(&obj,icon,"description",0,&result)==LAB_METADATA);
    CHECK(lab_proxy_send(&tile,sub,"applyStretchScale:",0,&result)==LAB_METADATA);
    CHECK(lab_proxy_send(&obj,view,"class",0,&result)==LAB_MISSING);
    CHECK(lab_proxy_send(&obj,icon,"noSuchMethod",0,&result)==LAB_MISSING);
    CHECK(lab_proxy_send(&obj,icon,"__isKindOfUIView",0,&result)==LAB_BOUND && !result);
    CHECK(!objc_msgSend(NULL,"class",0));
    return 1;
}
