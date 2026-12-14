// Controlled device-mode inputs for the relocated UserManagement routines.
#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#define CHECK(e) do { if(!(e)) { say("LIBKERNEL users failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern void dispatch_once_f(uintptr_t *,void *,void (*)(void *));
extern void lab_register_user(WordMethod,WordMethod,WordMethod);
extern Counter *objc_retainAutoreleaseReturnValue(Counter *);
extern Counter *lab_shared_getter(void *,const char *);
extern void lab_make_manager(void *);
extern Counter *lab_manager_init(void *,const char *);
extern unsigned lab_is_multi(void *,const char *);
extern void lab_mode_init(void);
extern Counter *lab_log_value;
extern const uint32_t lab_image_header[];

const char lab_startup_name[]="SB_STARTUP",lab_startup_format[]=" enableTelemetry=YES ",lab_init_name[]="init";
ClassRecord *lab_manager_class;
Counter *lab_manager;
uintptr_t lab_manager_once;
const char *lab_mode_key,*lab_type_key,*lab_multi_value,*lab_ephemeral_value;
unsigned char lab_multi,lab_ephemeral;
void *lab_mode_class;
static Counter *weak;
static unsigned errors,shared,created,reads,passes,lookups,sources,loads;
static unsigned checks,events,traces,extra,branches[2],values[4];
static int loaded;
static struct { const char *mode,*type; } fixture;

// Only constant strings and a borrowed dictionary cross these adapters.
// No keybag, notifications, user records or system logging are involved.
void *lab_mode_source(uintptr_t a,uintptr_t b) {
    if(a || b || loaded) errors++;
    sources++;
    return &fixture;
}
const char *lab_mode_lookup(void *obj,uintptr_t unused,const char *key) {
    lookups++;
    if(obj!=&fixture) { errors++; return NULL; }
    if(key==lab_mode_key) return fixture.mode;
    if(key==lab_type_key) return fixture.type;
    errors++;
    return NULL;
}
const char *lab_mode_claim(const char *s) {
    if(s && s!=fixture.mode && s!=fixture.type) errors++;
    return s;
}
void lab_mode_release(const void *obj) {
    if(obj && obj!=&fixture && obj!=fixture.mode && obj!=fixture.type) errors++;
}
unsigned lab_mode_equal(const char *s,uintptr_t unused,const char *value) {
    if(value!=lab_multi_value && value!=lab_ephemeral_value) { errors++; return 0; }
    return s && !strcmp(s,value);
}
void *lab_load_mode(void *cls) {
    if(cls!=lab_mode_class) errors++;
    if(!loaded) {
        lab_mode_init();
        loaded=1;
    }
    loads++;
    return cls;
}

uintptr_t lab_manager_super(Super *s,const char *cmd) {
    if(!s || s->current!=lab_manager_class || cmd!=lab_init_name) { errors++; return 0; }
    return objc_msgSendSuper2(s,cmd,0);
}
static uintptr_t init_manager(void *obj,const char *cmd,uintptr_t arg) {
    if(!obj || object_getClass(obj)!=lab_manager_class || created++) { errors++; return 0; }
    // Confirm that the original initializer clears _switchIsOccurring.
    unsigned char *flag=(unsigned char *)obj+16;
    *flag=1;
    Counter *result=lab_manager_init(obj,cmd);
    if(result!=obj || *flag) errors++;
    return (uintptr_t)result;
}
static uintptr_t shared_manager(void *cls,const char *cmd,uintptr_t arg) {
    if(cls!=lab_manager_class) { errors++; return 0; }
#ifdef __arm64e__
    Counter *obj=lab_shared_getter(cls,cmd);
#else
    struct { uintptr_t header[4]; void *receiver; } capture={{0},cls};
    dispatch_once_f(&lab_manager_once,&capture,lab_make_manager);
    Counter *obj=objc_retainAutoreleaseReturnValue(lab_manager);
#endif
    if(!shared++) objc_storeWeak(&weak,obj);
    if(!obj || obj!=weak || obj!=lab_manager || obj->isa!=lab_manager_class) errors++;
    return (uintptr_t)obj;
}
static uintptr_t multi_user(void *obj,const char *cmd,uintptr_t arg) {
    if(!obj || obj!=weak || strcmp(cmd,"isMultiUser")) { errors++; return 0; }
    reads++;
    return lab_is_multi(obj,cmd);
}
uintptr_t lab_send_shared(void *obj) { return objc_msgSend(obj,"sharedManager",0); }
uintptr_t lab_send_multi(void *obj) { return objc_msgSend(obj,"isMultiUser",0); }

int lab_startup_enabled(Counter *obj) {
    if(!obj || obj!=lab_log_value || lab_retain_count(obj)!=4 || checks!=passes) errors++;
    checks++;
    return passes==0;
}
void lab_startup_emit(const uint32_t *header,Counter *obj,unsigned kind,uintptr_t ident,
                      const char *name,const char *format,const uint16_t *payload,unsigned length) {
    if(passes || header!=lab_image_header || obj!=lab_log_value || kind!=1 || !ident ||
       name!=lab_startup_name || format!=lab_startup_format || length!=2 || !payload || *payload) errors++;
    events++;
}
static unsigned extra_manager_reads(unsigned n) {
#ifdef LAB_WALLPAPER
    return n-(n>1);
#else
    (void)n;
    return 0;
#endif
}
#ifdef LAB_WALLPAPER
static unsigned logins;
void *lab_wall_receiver(void) { return lab_manager_class; }
unsigned lab_login_fixture(void *obj) {
    if(obj!=lab_mode_class || !loaded || !lab_multi || passes!=logins+2) errors++;
    logins++;
    // Model a signed-in user in case two and the login screen in case three.
    return passes==3;
}
#endif
int lab_startup_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    if(code!=0x2b84002c || a || b || c || d || lab_retain_count(lab_log_value)!=3 ||
       checks!=passes+1 || events!=1 || shared!=passes+extra_manager_reads(passes)) errors++;
    traces++;
    return 0;
}
int lab_multi_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    if(code!=0x2b841f74 || a || b || c || d || !lab_multi || shared!=passes+1+extra_manager_reads(passes)) errors++;
    extra++;
    return 0;
}

int lab_user_setup(const char **field) {
    lab_mode_key=field[0]; lab_multi_value=field[1]; lab_type_key=field[2]; lab_ephemeral_value=field[3];
    CHECK(!strcmp(lab_mode_key,"MKBDeviceModeKey") && !strcmp(lab_multi_value,"MKBDeviceModeMultiUser"));
    CHECK(!strcmp(lab_type_key,"MKBUserTypeKey") && !strcmp(lab_ephemeral_value,"MKBUserTypeEphimeral"));
    lab_mode_class=&lab_mode_class;
    lab_register_user(shared_manager,init_manager,multi_user);
    lab_manager_class=objc_getClass("UMUserManager");
    CHECK(lab_manager_class && class_getInstanceSize(lab_manager_class)==40);
    CHECK(class_respondsToSelector(lab_manager_class,"isMultiUser"));
    CHECK(!class_respondsToSelector(lab_manager_class,"sharedManager"));
    CHECK(objc_opt_respondsToSelector(lab_manager_class,"sharedManager"));
    CHECK(!objc_opt_respondsToSelector(lab_manager_class,"isMultiUser"));
    return 1;
}
int lab_user_begin(unsigned pass) {
    CHECK(pass==passes && pass<4);
    // Reset only the modeled mode cache between independent fixtures.
    loaded=0;
    lab_multi=lab_ephemeral=0;
    fixture.mode=pass==0?NULL:pass==1?"single":"MKBDeviceModeMultiUser";
    fixture.type=pass==3?"MKBUserTypeEphimeral":"regular";
    return 1;
}
int lab_user_result(unsigned pass,unsigned branch,unsigned multi) {
    CHECK(pass==passes && pass<4 && !errors && branch==multi && multi==(pass>=2));
    CHECK(lab_multi==multi && lab_ephemeral==(pass==3) && loaded);
    unsigned again=extra_manager_reads(pass+1);
    CHECK(weak && weak==lab_manager && lab_manager_once==UINTPTR_MAX);
    CHECK(shared==pass+1+again && created==1 && traces==pass+1 && sources==traces);
    if(again!=extra_manager_reads(pass)) {
#ifdef LAB_SNAPSHOTS
        CHECK(lab_retain_count(weak)==3);
#else
        CHECK(lab_retain_count(weak)==4);
        objc_release(weak);
#endif
    } else CHECK(lab_retain_count(weak)==2);
    values[pass]=multi;
    branches[branch]++;
    // Change the source without invalidating the cache. The getter must
    // return its first result and leave both dictionary counters untouched.
    fixture.mode=multi?NULL:"MKBDeviceModeMultiUser";
    unsigned before=lookups;
    CHECK(lab_send_multi(weak)==multi && lookups==before && sources==traces);
    CHECK(!errors && reads==2*traces+again && loads==reads && extra==branches[1]);
    passes++;
    return 1;
}
int lab_user_drained(void) { return weak && lab_retain_count(weak)==1; }
int lab_user_finish(void) {
#ifdef LAB_WALLPAPER
    CHECK(logins==2);
#endif
    CHECK(passes==4 && events==1 && extra==2 && lookups==6 && !errors);
    objc_release(lab_manager);
    lab_manager=NULL;
    CHECK(!weak);
    return 1;
}
void lab_user_report(void) {
    say("LIBKERNEL SB users SB_STARTUP "); say_number(events); say(" event, "); say_number(traces);
    say(" traces, "); say_number(extra); say(" multi-user traces\n");
    say("LIBKERNEL SB users sharedManager "); say_number(shared); say(", init "); say_number(created);
    say(", isMultiUser "); say_number(reads); say(", singleton released\n");
    say("LIBKERNEL SB users missing "); say_number(values[0]); say(" single "); say_number(values[1]);
    say(" multi "); say_number(values[2]); say(" ephemeral "); say_number(values[3]);
    say(", "); say_number(sources); say(" fixture reads\n");
    say("LIBKERNEL SB users single branch "); say_number(branches[0]); say(" multi branch "); say_number(branches[1]);
    say(", "); say_number(lookups); say(" dictionary lookups\n");
}
