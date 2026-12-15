// The ARC fallback is deliberately unoptimized. Each retain scheduled
// for autorelease is paired with a real pool drain, even without a claim.
#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#define REQUIRE(e) do { if(!(e)) { say("LIBKERNEL SB failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
static unsigned returned,claimed;
#ifdef LAB_CONSTRUCT
static unsigned scene_claims;
Counter *objc_autoreleaseReturnValue(Counter *obj) {
    // The sender already owns a reference. The fallback consumes it at drain.
    return objc_autorelease(obj);
}
#endif
static unsigned startup_claims(void) {
#ifdef LAB_CONSTRUCT
    return claimed-scene_claims;
#else
    return claimed;
#endif
}
Counter *objc_retainAutoreleaseReturnValue(Counter *obj) {
    returned++;
    return objc_autorelease(objc_retain(obj));
}
Counter *objc_claimAutoreleasedReturnValue(Counter *obj) {
    claimed++;
    return objc_retain(obj);
}

extern void dispatch_once_f(uintptr_t *,void *,void (*)(void *));
extern int lab_sb_start(int,const char **);
extern const uint32_t lab_image_header[];
extern const char lab_event_name[],lab_empty_format[];
uintptr_t lab_once_token;
Counter *lab_log_value;
static uintptr_t guard_value;
const uintptr_t *lab_guard_cell;
static const char *arguments[2];
static unsigned initialized,checks,events,traces,stops,complete;
static bool enabled;
static Counter *observed;

#ifdef LAB_DEFAULTS
#ifdef LAB_USERS
#ifdef LAB_LANGUAGE
#ifdef LAB_VERSION
#ifdef LAB_ALERTS
// The alert controller claims both local and miscellaneous defaults.
enum { passes=4, handoffs=14, expected_objects=21 };
#elif defined(LAB_PREFERENCES)
// Five claimed returns in the thermal initializer, plus two warm-up sends.
enum { passes=4, handoffs=12, expected_objects=21 };
#else
enum { passes=4, handoffs=7, expected_objects=17 };
#endif
extern int lab_version_begin(unsigned),lab_version_result(unsigned,void **),lab_version_finish(void);
extern void lab_version_report(void);
#else
enum { passes=4, handoffs=5, expected_objects=16 };
#endif
extern int lab_language_begin(unsigned),lab_language_result(unsigned);
extern int lab_language_drained(void),lab_language_finish(void);
extern void lab_language_report(void);
#else
enum { passes=4, handoffs=5, expected_objects=6 };
#endif
extern int lab_user_begin(unsigned),lab_user_result(unsigned,unsigned,unsigned);
extern int lab_user_drained(void),lab_user_finish(void);
extern void lab_user_report(void);
#else
enum { passes=4, handoffs=3, expected_objects=5 };
#endif
extern int lab_defaults_begin(unsigned);
extern int lab_defaults_result(unsigned,unsigned);
extern int lab_defaults_drained(void);
extern int lab_defaults_finish(void);
extern void lab_defaults_report(void);
#else
enum { passes=2, handoffs=1, expected_objects=3 };
#endif
unsigned lab_entry_expected(void) {
#ifdef LAB_EVENTS
    // One typed allocation per SpringBoard singleton, freed before the next pass.
    unsigned total=expected_objects+passes;
#ifdef LAB_ROOT_INIT
    // Only the display client allocates and frees one UIResponder control.
    extern uint64_t lab_display_owner;
    total+=lab_display_owner!=0;
#ifdef LAB_TEARDOWN
    // Pre-registration control, direct and inherited teardown, unrelated control.
    if(lab_display_owner) total+=4;
#ifdef LAB_WEAK_TABLE
    // Two concrete tables, three equal/colliding keys, one proxy member.
    if(lab_display_owner) total+=6;
#ifdef LAB_AUTO_INIT
#ifdef LAB_CONTROLLER_LIFETIME
    if(lab_display_owner) total+=2; // Local finalizers on main and worker.
#ifdef LAB_CONSTRUCT
    if(lab_display_owner) total++; // Weak return dependency's scene proxy.
#ifdef LAB_SCENE_ASSISTANT
    if(lab_display_owner) total+=4; // One context and three owned values.
#ifdef LAB_EXTENDED_SRGB
    if(lab_display_owner) total++; // One owned extended-sRGB space.
#endif
#endif
#endif
#endif
    if(lab_display_owner) total+=3; // Two local child allocations and one base.
#endif
#endif
#endif
#endif
    return complete?total:0;
#else
    return complete?expected_objects:0;
#endif
}
static void initialize_log(void *context) {
    initialized++;
    lab_log_value=objc_alloc_init(lab_proxy_class("NSObject"));
    objc_storeWeak(&observed,lab_log_value);
}
void lab_init_log(void) {
    dispatch_once_f(&lab_once_token,NULL,initialize_log);
}

// These bindings observe the calls locally. No system tracing service runs.
static unsigned bad;
static unsigned expected_handoffs(unsigned n) {
#ifdef LAB_WALLPAPER
    return n*handoffs+2*(n-(n>1));
#elif defined(LAB_RESTORE)
    // Only the second pass matches and skips the extra localDefaults claim.
    return n*handoffs+n-(n>1);
#else
    return n*handoffs;
#endif
}
static unsigned expected_returns(unsigned n) {
#ifdef LAB_PREFERENCES
    return expected_handoffs(n)+2*n;
#else
    return expected_handoffs(n);
#endif
}
int lab_signpost_enabled(Counter *obj) {
    if(!obj || obj!=observed || !lab_instance_refs(obj) || lab_retain_count(obj)!=3 ||
       checks!=stops || returned!=expected_returns(stops)+1 || claimed!=expected_handoffs(stops)+1) bad=1;
    checks++;
    return enabled;
}
void lab_signpost_emit(const uint32_t *header,Counter *obj,unsigned kind,uintptr_t ident,
                       const char *name,const char *format,const uint16_t *payload,unsigned length) {
    if(!enabled || header!=lab_image_header || *header!=0xfeedfacf || obj!=observed ||
       kind!=1 || !ident || name!=lab_event_name || strcmp(name,"SB_STARTUP_PRE_APP_INSTANTIATION") ||
       format!=lab_empty_format || *format || length!=2 || !payload || *payload || checks!=stops+1) bad=1;
    events++;
}
int lab_kdebug_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    if(code!=0x2b844f60 || a || b || c || d || !observed || lab_retain_count(observed)!=2 ||
       checks!=traces+1 || events!=1) bad=1;
    traces++;
    return 0;
}
int lab_pool_checkpoint(void *pool,uintptr_t guard,int argc,const char **argv
#ifdef LAB_DEFAULTS
                        ,unsigned value
#ifdef LAB_USERS
                        ,unsigned branch,unsigned multi
#ifdef LAB_VERSION
                        ,void **frame
#endif
#endif
#endif
                        ) {
#ifdef LAB_DEFAULTS
    REQUIRE(lab_defaults_result(stops,value));
#ifdef LAB_USERS
#ifdef LAB_IO
    extern int lab_io_result(unsigned,unsigned);
    REQUIRE(lab_io_result(stops,multi));
#ifdef LAB_SQLITE
    extern int lab_sql_result(unsigned);
    REQUIRE(lab_sql_result(stops));
#ifdef LAB_LANGUAGE
#ifdef LAB_MIGRATION
    extern int lab_drain_images(unsigned);
    REQUIRE(lab_drain_images(stops));
#ifdef LAB_WALLPAPER
    extern int lab_drain_wall(unsigned);
    REQUIRE(lab_drain_wall(stops));
#ifdef LAB_CHRONO
    extern int lab_ch_drain(unsigned,void **);
    REQUIRE(lab_ch_drain(stops,frame));
#endif
#endif
#endif
    REQUIRE(lab_language_result(stops));
#ifdef LAB_VERSION
    REQUIRE(lab_version_result(stops,frame));
#endif
#endif
#endif
#endif
    REQUIRE(lab_user_result(stops,branch,multi));
#endif
#ifdef LAB_PRIORITY
    extern int lab_priority_checkpoint(unsigned);
    REQUIRE(lab_priority_checkpoint(stops));
#endif
#endif
    REQUIRE(pool && guard==guard_value && argc==1 && argv==arguments);
    REQUIRE(!bad && traces==stops+1 && observed);
#ifdef LAB_USERS
    REQUIRE(lab_retain_count(observed)==3);
#else
    REQUIRE(lab_retain_count(observed)==2);
#endif
    // Exercise the returned token before unwinding the synthetic boundary.
    REQUIRE(objc_autorelease(objc_retain(observed))==observed && lab_retain_count(observed)==(handoffs>=5?4:3));
    objc_autoreleasePoolPop(pool);
#ifdef LAB_DEFAULTS
    REQUIRE(lab_defaults_drained());
#ifdef LAB_USERS
    REQUIRE(lab_user_drained());
#ifdef LAB_LANGUAGE
    REQUIRE(lab_language_drained());
#endif
#endif
#endif
    REQUIRE(lab_retain_count(observed)==2);
    stops++;
    return 1;
}

static int ownership(void) {
    REQUIRE(!objc_claimAutoreleasedReturnValue(NULL) && !objc_retainAutoreleaseReturnValue(NULL));
    ClassRecord *root=lab_proxy_class("NSObject");
    Counter *weak=NULL,*obj=objc_alloc_init(root);
    REQUIRE(obj && objc_storeWeak(&weak,obj)==obj);
    void *pool=objc_autoreleasePoolPush();
    REQUIRE(objc_retainAutoreleaseReturnValue(obj)==obj && lab_retain_count(obj)==2);
    objc_release(obj);
    REQUIRE(weak);
    objc_autoreleasePoolPop(pool);
    REQUIRE(!weak);
    obj=objc_alloc_init(root);
    REQUIRE(obj && objc_storeWeak(&weak,obj)==obj);
    pool=objc_autoreleasePoolPush();
    Counter *held=objc_claimAutoreleasedReturnValue(objc_retainAutoreleaseReturnValue(obj));
    REQUIRE(held==obj && lab_retain_count(held)==3);
    objc_release(obj);
    objc_autoreleasePoolPop(pool);
    REQUIRE(weak==held && lab_retain_count(held)==1);
    objc_release(held);
    REQUIRE(!weak && !lab_live_instances());
    returned=claimed=0;
    return 1;
}

#ifdef LAB_UIKIT
#include "uikit_lab.h"
#ifdef LAB_EVENTS
#include "event_lab.h"
#endif
#endif

int lab_entry_test(void) {
    REQUIRE(!lab_live_instances() && !lab_once_token && ownership());
#ifdef LAB_PRIORITY
    extern int lab_priority_start(void);
    REQUIRE(lab_priority_start());
#endif
    arguments[0]="SpringBoard";
    // A local data cell models the prologue's guard indirection. The
    // checkpoint verifies that the frame contains the same value.
    guard_value=(uintptr_t)&guard_value^(uintptr_t)&arguments^(uintptr_t)&observed;
    lab_guard_cell=&guard_value;
    for(unsigned i=0;i<passes;i++) {
#ifdef LAB_DEFAULTS
        REQUIRE(lab_defaults_begin(i));
#ifdef LAB_USERS
        REQUIRE(lab_user_begin(i));
#ifdef LAB_IO
        extern int lab_io_begin(unsigned);
        REQUIRE(lab_io_begin(i));
#ifdef LAB_SQLITE
        extern int lab_sql_begin(unsigned);
        REQUIRE(lab_sql_begin(i));
#ifdef LAB_LANGUAGE
        REQUIRE(lab_language_begin(i));
#ifdef LAB_VERSION
        REQUIRE(lab_version_begin(i));
#endif
#endif
#endif
#endif
#endif
#endif
        enabled=i==0;
        void *outer=objc_autoreleasePoolPush();
        REQUIRE(lab_sb_start(1,arguments));
#ifdef LAB_UIKIT
        REQUIRE(kit.runs==i+1 && !bad);
#endif
        REQUIRE(initialized==1 && lab_once_token==UINTPTR_MAX && observed && observed==lab_log_value);
#ifdef LAB_CONSTRUCT
        REQUIRE(scene_claims==(lab_display_owner && i+1==passes));
#endif
        REQUIRE(stops==i+1 && events==1 && startup_claims()==expected_handoffs(stops) && returned==expected_returns(stops));
        objc_autoreleasePoolPop(outer);
        REQUIRE(lab_retain_count(observed)==1);
    }
#ifdef LAB_DEFAULTS
#ifdef LAB_VERSION
#ifdef LAB_PREFERENCES
    REQUIRE(pf_release());
#endif
    REQUIRE(lab_version_finish());
#endif
    REQUIRE(lab_defaults_finish());
#ifdef LAB_USERS
    REQUIRE(lab_user_finish());
#ifdef LAB_LANGUAGE
    REQUIRE(lab_language_finish());
#endif
#endif
#endif
    objc_release(lab_log_value);
    lab_log_value=NULL;
    REQUIRE(!observed && !lab_live_instances() && checks==passes && traces==passes && !bad);
    complete=1;
    return 1;
}
void lab_entry_report(void) {
#ifdef LAB_DEFAULTS
#ifdef LAB_UIKIT
    say("LIBKERNEL SB defaults 1322 instructions, ");
#elif defined(LAB_CHRONO)
    say("LIBKERNEL SB defaults 1282 instructions, ");
#elif defined(LAB_SNAPSHOTS)
    say("LIBKERNEL SB defaults 1254 instructions, ");
#elif defined(LAB_WALLPAPER)
    say("LIBKERNEL SB defaults 1007 instructions, ");
#elif defined(LAB_MIGRATION)
    say("LIBKERNEL SB defaults 801 instructions, ");
#elif defined(LAB_RESTORE)
    say("LIBKERNEL SB defaults 431 instructions, ");
#elif defined(LAB_PATHS)
    say("LIBKERNEL SB defaults 281 instructions, ");
#elif defined(LAB_VERSION)
    say("LIBKERNEL SB defaults 196 instructions, ");
#elif defined(LAB_LANGUAGE)
    say("LIBKERNEL SB defaults 152 instructions, ");
#elif defined(LAB_SQLITE)
    say("LIBKERNEL SB defaults 133 instructions, ");
#elif defined(LAB_IO)
    say("LIBKERNEL SB defaults 126 instructions, ");
#elif defined(LAB_USERS)
    say("LIBKERNEL SB defaults 105");
    say(" instructions, ");
#elif defined(LAB_PRIORITY)
    say("LIBKERNEL SB defaults 63 instructions, ");
#else
    say("LIBKERNEL SB defaults 61 instructions, ");
#endif
    say_number(stops);
    say(" runs, logging enabled "); say_number(events); say(" disabled "); say_number(checks-events); say("\n");
    lab_defaults_report();
    say("LIBKERNEL SB defaults "); say_number(startup_claims()); say(" claims, ");
    say_number(stops); say(" pools drained, both providers released\n");
#ifdef LAB_PRIORITY
    extern void lab_priority_report(void);
    lab_priority_report();
#ifdef LAB_USERS
    lab_user_report();
#ifdef LAB_IO
    extern void lab_io_report(void);
    lab_io_report();
#ifdef LAB_SQLITE
    extern void lab_sql_summary(void);
    lab_sql_summary();
#ifdef LAB_LANGUAGE
    lab_language_report();
#ifdef LAB_VERSION
    lab_version_report();
#ifdef LAB_PATHS
    extern void lab_paths_report(void);
    lab_paths_report();
#ifdef LAB_RESTORE
    extern void lab_sweep_report(void);
#ifdef LAB_WALLPAPER
    extern void lab_wall_report(void);
#ifdef LAB_SNAPSHOTS
    extern void lab_snap_report(void);
#ifdef LAB_CHRONO
    extern void lab_ch_report(void);
#ifdef LAB_UIKIT
#ifdef LAB_EVENTS
    lab_ev_report();
#endif
    lab_kit_report();
#endif
    lab_ch_report();
#endif
    lab_snap_report();
#endif
    lab_wall_report();
#endif
    lab_sweep_report();
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#else
    say("LIBKERNEL SB relocated prefix, project logging, "); say_number(stops);
    say(" calls "); say_number(initialized); say(" initialization "); say_number(claimed); say(" claims\n");
    say("LIBKERNEL SB "); say(lab_event_name); say(" enabled "); say_number(events);
    say(" disabled "); say_number(checks-events); say(", "); say_number(traces); say(" trace calls\n");
    say("LIBKERNEL SB first pool reached twice, drained, returned to harness before first class load\n");
#endif
}
