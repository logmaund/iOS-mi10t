// Process-local Darwin notification and NSLocale bindings for the launch client.
#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#define LANG_ERROR() do { if(!errors) { say("LIBKERNEL language adapter failure "); say_number(__LINE__); say("\n"); } errors++; } while(0)
#define CHECK(e) do { if(!(e)) { say("LIBKERNEL language failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
typedef void (*Callback)(void *,void *,const char *,void *,void *);
extern void dispatch_once_f(uintptr_t *,void *,void (*)(void *));
extern void lab_center_make(void *);
extern void lab_lang_callback(void *,void *,const char *,void *,void *);
extern void lab_locale_init(void *);
extern Counter *lab_locale_getter(void *,const char *),*lab_locale_private(void *,const char *);
extern void lab_lang_queue_init(void),lab_lang_pump(void);
extern int lab_lang_pending(void),lab_lang_running(void);

const char lab_lang_name[]="com.apple.language.changed";
const uint64_t lab_center_config=0x100000002ULL;
char lab_any_name,lab_any_object,lab_make_block,lab_change_block;
void *lab_allocator,*lab_null_observer,*lab_application,*lab_language_type;
unsigned char lab_center_flags,lab_lang_busy;
uintptr_t lab_center_token,lab_locale_token,lab_locale_state[5],lab_locale_storage[6];
static struct { uintptr_t reserved,flags; } center;
void *lab_center;
ClassRecord *lab_locale_class;
Counter *lab_languages;
static int observer,metadata;
static struct { Callback callback; const char *name; } registration;
static unsigned errors,created,registered,removed,ignored,delivered,initialized;
static unsigned preferred,private_calls,reads,claims,comparisons,equal_count,changed,managers,released,passes;
static Counter *saved,*candidate,*old,*setup;
static unsigned lock_checks;
typedef struct { const char *first,*second; } List;
static List before,after;
static int updating;

void lab_center_once(uintptr_t *token,void *block) {
    if(token!=&lab_center_token || block!=&lab_make_block || created) { LANG_ERROR(); return; }
    dispatch_once_f(token,block,lab_center_make);
}
void *lab_center_create(void *allocator,const uint64_t *config) {
    if(allocator || config!=&lab_center_config || *config!=0x100000002ULL || created++) LANG_ERROR();
    return &center;
}
void lab_center_check(void *c) {
    if(c!=&center || c!=lab_center || lab_center_flags!=2 || lab_center_token!=UINTPTR_MAX) LANG_ERROR();
}
unsigned lab_center_type(void *c) { lab_center_check(c); return 52; }
void lab_register_notification(void *c,const char *name,void *object,uintptr_t flags,
                               void *context,Callback callback,void *extra) {
    lab_center_check(c);
    if(name!=lab_lang_name || object!=&lab_any_object || flags!=0x80004 || context!=&observer ||
       callback!=lab_lang_callback || extra || registration.callback) { LANG_ERROR(); return; }
    registration.callback=callback;
    registration.name=name;
    registered++;
}
static void post(const char *name) {
    if(!registration.callback || strcmp(name,registration.name)) { ignored++; return; }
    registration.callback(lab_center,NULL,name,NULL,NULL);
    delivered++;
}
void lab_locale_once(uintptr_t *token,void (*fn)(void *)) {
    if(token!=&lab_locale_token || fn!=lab_locale_init || initialized++) { LANG_ERROR(); return; }
    dispatch_once_f(token,NULL,fn);
}
void *lab_language_source(unsigned currentUser) {
    if(currentUser || lab_locale_token!=UINTPTR_MAX || updating!=lab_lang_running()) LANG_ERROR();
    reads++;
    return updating?&after:&before;
}
Counter *lab_bridge_list(void *list,void *type) {
    if(list!=(updating?&after:&before) || type!=&metadata) LANG_ERROR();
    Counter *obj=objc_alloc_init(lab_proxy_class("NSObject"));
    Counter **slot=updating?&candidate:&saved;
    if(!obj || *slot) { LANG_ERROR(); return obj; }
    objc_storeWeak(slot,obj);
    return obj;
}
uintptr_t lab_locale_method(void *obj,const char *cmd,int internal) {
    if(obj!=lab_locale_class) { LANG_ERROR(); return 0; }
    if(internal) { private_calls++; return (uintptr_t)lab_locale_private(obj,cmd); }
    preferred++;
    return (uintptr_t)lab_locale_getter(obj,cmd);
}
uintptr_t lab_send_languages(void *cls) { return objc_msgSend(cls,"preferredLanguages",0); }
uintptr_t lab_send_private_languages(void *cls) { return objc_msgSend(cls,"_preferredLanguages",0); }
Counter *lab_lang_claim(Counter *obj) {
    if(!obj || obj!=(updating?candidate:saved) || lab_retain_count(obj)!=1) LANG_ERROR();
    claims++;
    return objc_retain(obj);
}
// Outside setup the original CBZ skips the lock coordinator entirely.
Counter *lab_setup_manager(void *app) {
    if(app || setup || !lab_lang_running()) LANG_ERROR();
    managers++;
    if(passes<2) return NULL;
    Counter *obj=objc_alloc_init(lab_proxy_class("NSObject"));
    objc_storeWeak(&setup,obj);
    return objc_autorelease(obj);
}
unsigned lab_setup_mode(Counter *obj) {
    if(obj!=setup || (!!obj)!=(passes>=2) || (obj && lab_retain_count(obj)!=2)) LANG_ERROR();
    return obj!=NULL;
}
void *lab_no_manager(void *app) {
    if(app || !setup || lab_retain_count(setup)!=1 || !lab_lang_running()) LANG_ERROR();
    lock_checks++;
    return NULL;
}
uintptr_t lab_nil(void *obj) { if(obj) LANG_ERROR(); return 0; }
unsigned lab_compare_languages(Counter *other,uintptr_t unused,Counter *list) {
    if(!updating || !lab_lang_running() || list!=candidate || other!=saved || saved!=lab_languages ||
       !list || !other || list==other || lab_lang_busy) LANG_ERROR();
    comparisons++;
    return !strcmp(before.first,after.first) && !strcmp(before.second,after.second);
}
void lab_lang_decision(Counter *obj,unsigned different) {
    if(obj!=candidate || !obj || different!=lab_lang_busy || different!=(passes&1) ||
       lab_retain_count(obj)!=2) LANG_ERROR();
    if(different) changed++; else equal_count++;
    objc_release(obj);
}
int lab_language_setup(void) {
    lab_null_observer=&observer;
    lab_language_type=&metadata;
    lab_locale_class=lab_proxy_class("NSLocale");
    CHECK(lab_locale_class && objc_opt_respondsToSelector(lab_locale_class,"preferredLanguages"));
    CHECK(objc_opt_respondsToSelector(lab_locale_class,"_preferredLanguages"));
    for(unsigned i=0;i<5;i++) lab_locale_state[i]=UINTPTR_MAX;
    lab_lang_queue_init();
    return 1;
}
int lab_language_begin(unsigned pass) {
    CHECK(pass==passes && !errors && !candidate && !lab_lang_pending() && !registration.callback);
    CHECK(lab_languages==saved && (!!saved)==(pass!=0));
    if(saved) CHECK(lab_retain_count(saved)==1);
    // The next store must retire the old list. Preserve its weak witness.
    if(saved) {
        objc_storeWeak(&old,saved);
        objc_storeWeak(&saved,NULL);
    }
    before=(List){"en-US","fr-FR"};
    after=before;
    if(pass==1) after.second="de-DE";
    if(pass==3) after=(List){"fr-FR","en-US"};
    lab_lang_busy=0;
    return 1;
}
int lab_language_result(unsigned pass) {
    CHECK(pass==passes && !errors && created==1 && initialized==1 && registered==pass+1);
    CHECK(!old);
    if(pass) released++;
    CHECK(lab_languages && saved==lab_languages && lab_retain_count(saved)==2);
    CHECK(!lab_locale_state[1] && !lab_locale_state[2] && !lab_locale_state[4]);
    CHECK(!(uint32_t)lab_locale_state[0] && !(uint32_t)lab_locale_state[3]);
    post("com.apple.unrelated");
    CHECK(!lab_lang_pending());
    char name[sizeof(lab_lang_name)];
    memcpy(name,lab_lang_name,sizeof(name));
    updating=1;
    post(name);
    CHECK(lab_lang_pending() && !candidate && reads==2*pass+1 && comparisons==pass);
    lab_lang_pump();
    updating=0;
    CHECK(!errors && !lab_lang_pending());
    CHECK(comparisons==pass+1 && managers==comparisons);
    CHECK(lock_checks==(pass<2?0:pass-1));
    CHECK(preferred==2*comparisons && private_calls==preferred && reads==preferred && claims==reads);
    CHECK(candidate && lab_retain_count(candidate)==1 && lab_lang_busy==(pass&1));
    registration.callback=NULL;
    registration.name=NULL;
    removed++;
    post(name);
    CHECK(!lab_lang_pending() && delivered==removed && ignored==2*removed);
    passes++;
    return 1;
}
int lab_language_drained(void) {
    CHECK(!setup && !candidate && saved && saved==lab_languages && lab_retain_count(saved)==1);
    released++;
    return 1;
}
int lab_language_finish(void) {
    CHECK(!errors && passes==4 && equal_count==2 && changed==2 && !candidate);
    objc_release(lab_languages);
    lab_languages=NULL;
    CHECK(!saved);
    released++;
    return 1;
}
void lab_language_report(void) {
    say("LIBKERNEL SB language "); say_number(created); say(" Darwin center, ");
    say_number(removed); say(" observers removed, "); say_number(ignored); say(" unrelated or removed ignored\n");
    say("LIBKERNEL SB language "); say_number(delivered); say(" callbacks, ");
    say_number(comparisons); say(" main queue deliveries, "); say_number(equal_count); say(" equal, ");
    say_number(changed); say(" changed\nLIBKERNEL SB language NSLocale ");
    say_number(preferred); say(" preferred, "); say_number(private_calls); say(" private, ");
    say_number(initialized); say(" initialization, "); say_number(released); say(" lists released\n");
}
