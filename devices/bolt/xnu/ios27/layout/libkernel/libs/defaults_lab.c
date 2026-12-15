// One cache-backed dynamic Boolean. Project bindings are local to this client.
// No writes to user defaults, kernel memory policy or XPC services.
#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#define CHECK(e) do { if(!(e)) { say("LIBKERNEL defaults failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern void dispatch_once_f(uintptr_t *,void *,void (*)(void *));
extern void lab_register_defaults(WordMethod,WordMethod);
extern Counter *objc_retainAutoreleaseReturnValue(Counter *);
extern Counter *lab_local_defaults(ClassRecord *,const char *);
extern void lab_make_local(void *);
extern void lab_make_misc(void *);
extern Counter *lab_misc_getter(Counter *,const char *);
extern void *_NSConcreteStackBlock[];

ClassRecord *lab_defaults_class,*lab_local_class,*lab_misc_class;
uintptr_t lab_local_once,lab_misc_once;
Counter *lab_local_object;
int32_t lab_misc_offset;
#ifdef LAB_VERSION
enum { local_sends=2 };
#else
enum { local_sends=1 };
#endif
#if defined(__arm64e__) || defined(LAB_VERSION)
void *lab_stack_class;
uint64_t lab_block_flags;
uintptr_t lab_descriptor[3];
#endif
static Counter *weak_local,*weak_misc;
static unsigned locals,miscs,reads,requests,previous_requests,errors;
static const char *domain,*key,*limit_selector;
static bool registered_value;
static int override=-1;

static int configure(const char *suite,const char *name,int value) {
    if(!suite || !name || strcmp(suite,domain) || strcmp(name,key) || value< -1 || value>1)
        return 0;
    override=value;
    return 1;
}
static Counter *lazy(void) {
    Counter *obj=NULL;
    if(lab_local_object) memcpy(&obj,(uint8_t *)lab_local_object+lab_misc_offset,sizeof(obj));
    return obj;
}
void lab_init_local(void) { dispatch_once_f(&lab_local_once,NULL,lab_make_local); }
#ifdef LAB_PREFERENCES
extern Counter *lab_pf_external(void *,const char *);
extern Counter *lab_pf_external_object;
extern ClassRecord *lab_pf_external_class;
#endif
bool lab_defaults_bound(const LabMethod *m) {
    return lab_defaults_class && (m->key&1) && m->key==lab_proxy_key(lab_defaults_class)+1 &&
           (!strcmp(m->selector,"localDefaults")
#ifdef LAB_PREFERENCES
            || !strcmp(m->selector,"externalDefaults")
#endif
           ) && !strcmp(m->types,"@16@0:8") &&
           !strcmp(m->source,"/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard");
}
int lab_defaults_send(void *obj,const LabMethod *m,uintptr_t *out) {
    if(obj!=lab_defaults_class) return LAB_MISSING;
#ifdef LAB_PREFERENCES
    if(!strcmp(m->selector,"externalDefaults")) {
        Counter *external=lab_pf_external(obj,m->selector);
        if(!external || external!=lab_pf_external_object || external->isa!=lab_pf_external_class)
            return LAB_MISSING;
        *out=(uintptr_t)external;
        return LAB_BOUND;
    }
#endif
    Counter *result=lab_local_defaults(obj,m->selector);
    if(!locals++) objc_storeWeak(&weak_local,result);
    if(!result || result!=weak_local || result!=lab_local_object || result->isa!=lab_local_class)
        return LAB_MISSING;
    *out=(uintptr_t)result;
    return LAB_BOUND;
}
static uintptr_t miscellaneous(void *obj,const char *cmd,uintptr_t arg) {
    if(!obj || obj!=lab_local_object) { errors++; return 0; }
#ifdef __arm64e__
    Counter *result=lab_misc_getter(obj,cmd);
#else
    // The baseline CPUs use a borrowed context in place of the ARM64e
    // stack block. Both paths run the cache's actual allocation callback.
    struct { uintptr_t header[4]; void *receiver; } capture={{0},obj};
    dispatch_once_f(&lab_misc_once,&capture,lab_make_misc);
    Counter *result=objc_retainAutoreleaseReturnValue(lazy());
#endif
    if(!miscs++) objc_storeWeak(&weak_misc,result);
    if(!result || result!=weak_misc || result!=lazy() || result->isa!=lab_misc_class) errors++;
    return (uintptr_t)result;
}
// Additional sends follow the entry checkpoint during the launch callback.
#ifdef LAB_ALERTS
enum { late_sends=3, late_misc=1 };
#elif defined(LAB_PREFERENCES)
enum { late_sends=2, late_misc=0 };
#else
enum { late_sends=0, late_misc=0 };
#endif
static unsigned local_count(unsigned n) {
#ifdef LAB_RESTORE
    return n*(local_sends+late_sends)+n-(n>1);
#else
    return n*local_sends;
#endif
}
static uintptr_t dynamic_limit(void *obj,const char *cmd,uintptr_t arg) {
    if(!obj || obj!=weak_misc || strcmp(cmd,limit_selector) || reads*(1+late_misc)+1!=miscs || locals!=local_count(reads)+1) {
        errors++;
        return 0;
    }
    reads++;
    return override<0?registered_value:override;
}
uintptr_t lab_send_local(void *obj) { return objc_msgSend(obj,"localDefaults",0); }
uintptr_t lab_send_misc(void *obj) { return objc_msgSend(obj,"miscellaneousDefaults",0); }
uintptr_t lab_send_limits(void *obj) { return objc_msgSend(obj,limit_selector,0); }
void lab_transaction_request(void) { requests++; }

int lab_defaults_setup(const char *suite,const char *name,const char *sel,int offset,bool value) {
    domain=suite; key=name; limit_selector=sel; registered_value=value;
    CHECK(offset==176 && registered_value);
    lab_misc_offset=offset;
#if defined(__arm64e__) || defined(LAB_VERSION)
    lab_stack_class=_NSConcreteStackBlock;
    lab_block_flags=0xc0000000;
    lab_descriptor[0]=0xc0008000;
    lab_descriptor[1]=40;
    lab_descriptor[2]=(uintptr_t)"v8@?0";
#endif
    lab_register_defaults(miscellaneous,dynamic_limit);
    lab_defaults_class=lab_proxy_class("SBDefaults");
    lab_local_class=objc_getClass("SBLocalDefaults");
    lab_misc_class=objc_getClass("SBMiscellaneousDefaults");
    CHECK(lab_defaults_class && lab_local_class && lab_misc_class);
    CHECK(class_getInstanceSize(lab_local_class)==376 && class_getInstanceSize(lab_misc_class)==48);
    CHECK(objc_opt_respondsToSelector(lab_defaults_class,"localDefaults"));
    CHECK(!class_respondsToSelector(lab_defaults_class,"localDefaults"));
    CHECK(class_respondsToSelector(lab_local_class,"miscellaneousDefaults"));
    CHECK(class_respondsToSelector(lab_misc_class,limit_selector));
    CHECK(!class_respondsToSelector(lab_local_class,limit_selector));
    CHECK(!class_respondsToSelector(lab_misc_class,"setEnableDynamicJetsamLimits:"));
    CHECK(!configure("another.domain",key,0) && !configure(domain,"another.key",0));
    CHECK(!configure(domain,key,2) && !configure(domain,key,-2) && override==-1);
    return 1;
}
int lab_defaults_begin(unsigned pass) {
    CHECK(pass==reads && pass<4);
    previous_requests=requests;
    if(pass==0) return override==-1;
    return configure(domain,key,pass==1?0:pass==2?1:-1);
}
int lab_defaults_result(unsigned pass,unsigned value) {
    CHECK(!errors && pass<4 && value==(pass!=1));
    CHECK(requests==previous_requests+value && reads==pass+1 && locals+late_sends==local_count(reads) && miscs+late_misc==reads*(1+late_misc));
    CHECK(lab_local_once==UINTPTR_MAX && lab_misc_once==UINTPTR_MAX);
    unsigned refs=1+local_sends;
#ifdef LAB_RESTORE
#ifdef LAB_SNAPSHOTS
    if(pass!=1) refs++;
#else
    if(pass!=1) refs+=2;
#endif
#endif
    CHECK(weak_local && weak_misc && lab_retain_count(weak_local)==refs && lab_retain_count(weak_misc)==2);
    return 1;
}
int lab_defaults_drained(void) {
    CHECK(weak_local && weak_misc && lab_retain_count(weak_local)==1 && lab_retain_count(weak_misc)==1);
    return 1;
}
int lab_defaults_finish(void) {
    CHECK(reads==4 && miscs==reads*(1+late_misc) && locals==local_count(reads) && requests==3 && override==-1);
    Counter *old=lazy(),*empty=NULL;
    memcpy((uint8_t *)lab_local_object+lab_misc_offset,&empty,sizeof(empty));
    objc_release(old);
    objc_release(lab_local_object);
    lab_local_object=NULL;
    CHECK(!weak_local && !weak_misc);
    return 1;
}
void lab_defaults_report(void) {
    say("LIBKERNEL SB defaults localDefaults "); say_number(locals);
    say(" miscellaneousDefaults "); say_number(miscs);
    say(" enableDynamicJetsamLimits "); say_number(reads); say("\n");
    say("LIBKERNEL SB defaults "); say(domain); say(" "); say(key);
    say(" registered "); say_number(registered_value); say(" false 0 true 1 removed 1\n");
    say("LIBKERNEL SB defaults 2 lazy providers, slot "); say_number(lab_misc_offset);
    say(", "); say_number(requests); say(" transaction requests observed locally\n");
}
