#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#define CHECK(x) do { if(!(x)) { say("LIBKERNEL property test failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern int property_client(Counter *,Counter *,Counter *);
static unsigned completed;
unsigned lab_property_expected(void) { return completed?property_count+4:0; }

static int exercise(const LabProperty *p) {
    const LabIvar *v=p->field;
    ClassRecord *cls=lab_proxy_class(lab_table_name(v->key));
    CHECK(class_getProperty(cls,p->name)==p && lab_proxy_bound(cls,p->get.selector));
    Counter *obj=objc_alloc_init(cls);
    CHECK(obj && lab_initialized(obj));
    uintptr_t pattern=*v->types=='B'?1:0xc01a400000000001ULL,result=0;
    int fp=*v->types=='d';
    if(!p->set.table) {
        // Seed read-only fixtures through the test harness, never a setter.
        CHECK(lab_scalar(obj,v,v->types,&pattern,v->width,true));
    } else {
        CHECK(lab_proxy_bound(cls,p->set.selector));
        if(fp) {
            double d;
            memcpy(&d,&pattern,8);
            CHECK(lab_property_double(obj,p->set.selector,true,&d));
        } else {
            CHECK(lab_proxy_send(obj,cls,p->set.selector,pattern,&result)==LAB_BOUND && !result);
        }
    }
    if(fp) {
        double d=0;
        CHECK(lab_property_double(obj,p->get.selector,false,&d));
        memcpy(&result,&d,8);
    } else CHECK(lab_proxy_send(obj,cls,p->get.selector,0,&result)==LAB_BOUND);
    CHECK(result==pattern && obj->isa==cls);
    uint8_t *bytes=(uint8_t *)obj;
    for(size_t i=8;i<class_getInstanceSize(cls);i++) {
        unsigned expected=i>=v->offset && i<v->offset+v->width?((uint8_t *)&pattern)[i-v->offset]:0;
        CHECK(bytes[i]==expected);
    }
    objc_release(obj);
    return 1;
}

int lab_property_test(void) {
    CHECK(!lab_live_instances() && property_count);
    for(unsigned i=0;i<property_count;i++) CHECK(exercise(properties+i));
    ClassRecord *parent=lab_proxy_class("SBApplication");
    ClassRecord *child=lab_proxy_class("SBWebApplication");
    const LabProperty *p=class_getProperty(child,"restoringIcon");
    CHECK(p && p==class_getProperty(parent,"restoringIcon"));
    CHECK(!strcmp(property_getName(p),"restoringIcon") &&
          !strcmp(property_getAttributes(p),"TB,N,GisRestoringIcon,V_isRestoringApplicationFromHiding"));
    CHECK(!class_getProperty(object_getClass(child),"restoringIcon") &&
          !class_getProperty(child,"playingAudio") && !class_getProperty(child,NULL));
    Counter *app=objc_alloc(child);
    uintptr_t out=0;
    CHECK(app && lab_proxy_send(app,child,"setRestoringIcon:",1,&out)==LAB_MISSING);
    CHECK(objc_msgSend(app,"init",0)==(uintptr_t)app);
    CHECK(lab_proxy_send(app,child,"setRestoringIcon:",2,&out)==LAB_MISSING);
    CHECK(lab_proxy_send(app,child,"setPlayingAudio:",1,&out)==LAB_METADATA);
    Counter *history=objc_alloc_init(lab_proxy_class("SBProductivityGestureEducationActivationHistory"));
    Counter *coordinator=objc_alloc_init(lab_proxy_class("SBContinuityDisplayAuthenticationCoordinator"));
    CHECK(history && coordinator);
    CHECK(lab_proxy_send(coordinator,coordinator->isa,"heartbeatInterval",0,&out)==LAB_METADATA);
    CHECK(property_client(app,history,coordinator));
    CHECK(objc_msgSend(app,"isRestoringIcon",0)==1);
    objc_msgSend(app,"setRestoringIcon:",0);
    CHECK(!objc_msgSend(app,"isRestoringIcon",0));
    double d=25;
    CHECK(!lab_property_double(app,"isRestoringIcon",false,&d));
    CHECK(!lab_property_double(coordinator,"heartbeatInterval",true,&d));
    Counter *element=objc_alloc_init(lab_proxy_class("SBSwitcherAccessoryLayoutElement"));
    CHECK(element && class_getProperty(element->isa,"type"));
    CHECK(lab_proxy_send(element,element->isa,"setType:",1,&out)!=LAB_BOUND);
    CHECK(!objc_msgSend(element,"type",0));
    objc_release(element); objc_release(coordinator); objc_release(history); objc_release(app);
    CHECK(!lab_live_instances());
    completed=1;
    return 1;
}
