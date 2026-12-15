// Per-launch UIKit adapters. The shared keyboard client is process scoped.
static struct {
    char keyboard_scene,keyboard,arbiter,remote_class,remote,activity,server_class,manager_class,monitor_class;
#ifdef LAB_CONTROLLER
    void *server[5];
#else
    char server;
#endif
    char manager,monitor,screen,fbs,client_settings,server_settings;
    struct { void *owner; WSScene *scene; } metrics;
    unsigned pass,observed,selected,initialized,resolved,cleared,ready,launched,services,orientation;
} ca;
void *lab_ca_keyboard_scene;
void *lab_ca_keyboard;
void *lab_ca_arbiter;
void *lab_ca_remotes;
void *lab_ca_activity;
void *lab_ca_server;
void *lab_ca_manager;
void *lab_ca_monitor_class;
void *lab_ca_screen_class;
void *lab_ca_fbs_class;
const int lab_ca_delegate_offset=16,lab_ca_server_offset=1728,lab_ca_manager_offset=1736,
          lab_ca_monitor_offset=1192,lab_ca_metrics_offset=456;
char lab_ca_block,lab_ca_assoc;
uintptr_t lab_ca_token;
static char shared_keyboard;
void *lab_ca_client;
extern Counter *lab_ca_delegate(Counter *);
extern void lab_ca_did(Counter *,const char *,Counter *);
extern void lab_ca_screen(void *,void *,WSScene *),lab_ca_fbs(void *,void *,WSScene *);
extern uintptr_t lab_ca_rotation(WSScene *);
extern int lab_compose(unsigned,unsigned,uint32_t *);

void lab_ca_observe(void) {
    // UIApplicationMain pops its launch pool after setup, before scene creation.
    ca=(typeof(ca)){.pass=kit.runs+1};
    lab_ca_keyboard_scene=&ca.keyboard_scene;
    lab_ca_keyboard=&ca.keyboard;
    lab_ca_arbiter=&ca.arbiter;
    lab_ca_remotes=&ca.remote_class;
    lab_ca_activity=&ca.activity;
    lab_ca_server=&ca.server_class;
    lab_ca_manager=&ca.manager_class;
    lab_ca_monitor_class=&ca.monitor_class;
    lab_ca_screen_class=&ca.screen;
    lab_ca_fbs_class=&ca.fbs;

    EV_CHECK(ws.trace==4 && ws.started && !ws.locked && ca.pass>=1 && ca.pass<=4);
    ca.observed++;
}
unsigned lab_ca_oop(void *kb) {
    EV_CHECK(kb==lab_ca_keyboard && ca.observed==1);
    return ca.pass==1;
}
unsigned lab_ca_autofill(void *kb) {
    EV_CHECK(kb==lab_ca_keyboard && ca.pass!=1);
    return ca.pass!=2;
}
unsigned lab_ca_process(void *kb) {
    EV_CHECK(kb==lab_ca_keyboard && ca.pass>=3);
    return ca.pass==3;
}
void lab_ca_once(uintptr_t *token,void *block) {
    EV_CHECK(token==&lab_ca_token && block==&lab_ca_block && !lab_ca_client && ca.pass==1);
    lab_ca_client=&shared_keyboard;
    lab_ca_token=UINTPTR_MAX;
}
void *lab_ca_remote(void *cls) {
    EV_CHECK(cls==lab_ca_remotes && !(ca.pass&1));
    return &ca.remote;
}
void lab_ca_keyboard_ready(void *client) {
    EV_CHECK(lab_ca_token==UINTPTR_MAX && client==((ca.pass&1)?&shared_keyboard:&ca.remote));
    ca.selected++;
}
void lab_ca_activity_init(void *cls) {
    EV_CHECK(cls==lab_ca_activity && ca.selected==1);
    ca.initialized++;
}
ClassRecord *lab_ca_resolve(const char *name) {
    EV_CHECK(name==lab_kit_app_name && ca.initialized==1);
    ca.resolved++;
    return lab_proxy_class(name);
}
unsigned lab_ca_subclass(ClassRecord *cls,void *cmd,ClassRecord *owner) {
    (void)cmd;
    EV_CHECK(cls==kit.principal && owner==lab_ws_app_class);
    return cls==kit.principal && owner==lab_ws_app_class;
}
void lab_ca_clear(Counter *app,void *key,void *val,unsigned policy) {
    EV_CHECK(app==lab_ev_app && key==&lab_ca_assoc && !val && policy==1 && !ev_slot(16));
    ca.cleared++;
}
void lab_ca_ready(unsigned id,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    EV_CHECK(ca.resolved==1 && ca.cleared==1 && lab_ca_delegate(lab_ev_app)==lab_ev_app &&
             id==0x2b8700dc && a==53 && !(b|c|d));
    ca.ready++;
}
void lab_ca_launch_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    EV_CHECK(ca.ready==1 && code==0x2b84003c && !(a|b|c|d));
    ca.launched++;
}
void *lab_ca_new(void *cls) {
    EV_CHECK(ca.launched==1);
    if(cls==lab_ca_server) return &ca.server;
    if(cls==lab_ca_manager) return &ca.manager;
    EV_CHECK(cls==lab_ca_monitor_class);
    return &ca.monitor;
}
void *lab_ca_monitor(void *obj,void *cmd,void *handle) {
    (void)cmd;
    EV_CHECK(obj==&ca.monitor && handle==&ca.manager);
    ca.services++;
    return obj;
}
#ifdef LAB_CONTROLLER
#include "controller_lab.h"
#ifdef LAB_SPLASH
#include "splash_lab.h"
#ifdef LAB_BUTTONS
#include "buttons_lab.h"
#ifdef LAB_RESTART
#include "restart_lab.h"
#ifdef LAB_APPEARANCE
#include "appearance_lab.h"
#ifdef LAB_PREFERENCES
#include "preferences_lab.h"
#ifdef LAB_POLICY
#include "policy_lab.h"
#ifdef LAB_ALERTS
#include "alerts_lab.h"
#ifdef LAB_NOTIFICATION_CENTER
#include "notification_lab.h"
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#ifdef LAB_DELEGATE_CONTEXT
#include "delegate_context.h"
#endif
static int ca_launch(void) {
    Counter *delegate=lab_ca_delegate(lab_ev_app);
    REQUIRE(ca.pass==kit.runs && delegate==lab_ev_app && !ca.launched);
#ifdef LAB_CONTROLLER
    st_prepare();
#ifdef LAB_SPLASH
    dp_prepare();
#ifdef LAB_BUTTONS
    hb_prepare();
#ifdef LAB_RESTART
    rs_prepare();
#ifdef LAB_APPEARANCE
    ap_prepare();
#ifdef LAB_PREFERENCES
    pf_prepare();
#ifdef LAB_POLICY
    gp_prepare();
#ifdef LAB_ALERTS
    ma_prepare();
#ifdef LAB_NOTIFICATION_CENTER
    nc_prepare();
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#ifdef LAB_DELEGATE_CONTEXT
    REQUIRE(delegate_before_launch(delegate));
#endif
    lab_ca_did(delegate,"applicationDidFinishLaunching:",lab_ev_app);
#ifdef LAB_CONTROLLER
    REQUIRE(st_finish());
#ifdef LAB_DELEGATE_CONTEXT
    REQUIRE(delegate_after_launch(delegate));
#endif
#endif
    REQUIRE(ca.launched==1 && ca.services==1 && ev_slot(1728)==&ca.server &&
            ev_slot(1736)==&ca.manager && ev_slot(1192)==&ca.monitor);
    return !bad;
}

unsigned lab_ca_mode(void *settings) {
    EV_CHECK(settings==&ws.settings);
    return ca.pass==1?100:0;
}
unsigned lab_ca_receives(void *record) {
    EV_CHECK(record==&ws.definition && ca.pass!=1);
    return ca.pass==2;
}
void *lab_ca_metrics(void *owner) {
    EV_CHECK(owner==(ca.pass<=2?lab_ca_screen_class:lab_ca_fbs_class));
    ca.metrics.owner=owner;
    return &ca.metrics;
}
void lab_ca_scene_store(WSScene **slot,WSScene *scene) {
    EV_CHECK(slot==&ca.metrics.scene && !*slot && scene==&ws.scene);
    *slot=scene;
}
void lab_ca_attach(void *metrics,void *cmd,WSScene *scene) {
    EV_CHECK(metrics==&ca.metrics && scene->fields[56]==metrics);
    if(ca.metrics.owner==lab_ca_screen_class) lab_ca_screen(metrics,cmd,scene);
    else lab_ca_fbs(metrics,cmd,scene);
}
unsigned lab_ca_device(WSScene *scene) {
    EV_CHECK(ca.metrics.scene==scene && scene==&ws.scene);
    return ca.pass==2;
}
void *lab_ca_client_settings(WSScene *scene) {
    EV_CHECK(scene==&ws.scene && ca.pass==2);
    return &ca.client_settings;
}
void *lab_ca_server_settings(WSScene *scene) {
    EV_CHECK(scene==&ws.scene && ca.pass!=2);
    return &ca.server_settings;
}
uintptr_t lab_ca_orientation(void *settings) {
    EV_CHECK(settings==(ca.pass==2?&ca.client_settings:&ca.server_settings));
    static const unsigned values[]={2,3,4,1};
    return values[ca.pass-1];
}
static int ca_metrics_ready(WSScene *scene) {
    ca.orientation=lab_ca_rotation(scene);
    REQUIRE(!lab_ca_rotation(NULL) && ca.orientation==(ca.pass%4)+1 && !bad);
    return 1;
}
static void ca_report(void) {
    say("LIBKERNEL SB delegate 4 self assignments, 4 launch prefixes, 12 status objects\n");
    say("LIBKERNEL SB keyboard 2 automatic, 2 remote, 1 shared initialization\n");
    say("LIBKERNEL SB orientation 2 screen, 2 scene, 4 rotations, 2 landscape\n");
    say("LIBKERNEL SB composition 8 transactions, 24 sublayers, 8 commits\n");
}
