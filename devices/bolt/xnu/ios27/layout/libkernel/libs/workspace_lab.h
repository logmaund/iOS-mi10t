// Guest connections for the 24A446 FrontBoard and UIKit paths. No host or
// system scene service is contacted. These records live for a single pass.
typedef struct { void *isa; uint64_t flags; void *delegate,*queue; } WSOptions;
typedef struct { void *isa,*serial,*queue,*reserved[2],*delegate,*dictionary; uint64_t tail[3]; } WSWorkspace;
typedef struct { void *isa,*identity,*client,*spec; } WSDefinition;
typedef struct { void *isa; const char *name,*workspace,*internal; } WSIdentity;
typedef struct { ClassRecord *isa; void *fields[64]; } WSScene;
typedef struct { double x,y,width,height; } WSRect;
typedef struct { ClassRecord *isa; WSScene *scene; WSRect frame; uint8_t padding[880]; } WSWindow;
_Static_assert(sizeof(WSScene)==520 && sizeof(WSWindow)==928,"Window layout");
_Static_assert(offsetof(WSWorkspace,delegate)==40 && sizeof(WSOptions)==32,"Workspace layout");
void *lab_ws_app_class,*lab_ws_option_class,*lab_ws_owner,*lab_ws_coupler,*lab_ws_dict_class,
     *lab_ws_queue_class,*lab_ws_client,*lab_ws_scene_class,*lab_ws_substrate_class,*lab_ws_binder_class;
char lab_ws_mutex,lab_ws_started,lab_ws_evaluator_class;
const char lab_ws_label[]="com.apple.frontboardservices.workspace";
const char lab_ws_init_name[]="initWithSession:connectionOptions:";
const int lab_ws_binder_offset=352;
static const char scene_id[]="SpringBoard.main",domain_id[]="SpringBoard";
const char *lab_ws_launch_id;
extern void *lab_ws_delegate(void *),*lab_ws_getqueue(void *);
extern unsigned lab_ws_monitor(void *),lab_ws_endpoint(void *);
extern WSIdentity *lab_ws_makeid(void *,void *,const char *,const char *,const char *);
extern unsigned lab_ws_idvalid(WSIdentity *);
extern const char *lab_ws_identifier(WSIdentity *);
extern WSDefinition *lab_ws_newdef(void *);
extern void lab_ws_setIdentity(void *,void *,void *),lab_ws_setClientIdentity(void *,void *,void *);
extern void lab_ws_setSpecification(void *,void *,void *);
extern void *lab_ws_identity(void *),*lab_ws_clientIdentity(void *),*lab_ws_specification(void *);
extern unsigned lab_ws_valid(void *);
extern WSScene *lab_ws_scene(WSScene *,const char *,void *,void *);
extern WSWindow *lab_ws_win(WSWindow *,void *,WSScene *);
extern void lab_ws_visible(WSWindow *);
extern uint64_t lab_display_owner;
extern int lab_window_open(void),lab_window_present(unsigned);
#ifdef LAB_SCENE_HOLDER
// The existing scene is a pass-scoped record, outside the heap object table.
// Register one non-owning slot for its lifetime. No policy query is implemented.
typedef struct { void *isa; unsigned char reserved[56]; WSScene *holder; } WSBinder;
_Static_assert(sizeof(WSBinder)==72 && offsetof(WSBinder,holder)==64,"Context binder layout");
#endif
static struct {
    WSOptions options;
    WSWorkspace workspace;
    WSDefinition definition;
    WSIdentity id;
    WSScene scene;
    WSWindow window,*key;
    char option,owner,coupler,dict_class,dict,client,serial_class,serial,quality,fence;
    char domain,ids,id_class,def_class,spec,app,session,connection,settings,space,evaluator;
    char substrate_class,binder_class,substrate;
#ifdef LAB_SCENE_HOLDER
    WSBinder binder;
    WSScene **weak_slot;
#else
    char binder;
#endif
    bool locked,started,allocated,configured,attached,shown;
    unsigned trace,bindings,updates,orders,frames[2];
} ws;

#ifdef LAB_COMPOSITION
#include "composition_lab.h"
#ifdef LAB_SCENE_SPACE
#include "scene_space.h"
#endif
#endif

static void ws_prepare(void) {
    EV_CHECK(!lab_ws_started && !ws.key && !ws.locked);
    ws=(typeof(ws)){0};
    lab_ws_option_class=&ws.option;
    lab_ws_owner=&ws.owner;
    lab_ws_coupler=&ws.coupler;
    lab_ws_dict_class=&ws.dict_class;
    lab_ws_queue_class=&ws.serial_class;
    lab_ws_client=&ws.client;
    lab_ws_scene_class=lab_proxy_class("UIWindowScene");
    lab_ws_app_class=lab_proxy_class("UIApplication");
    lab_ws_substrate_class=&ws.substrate_class;
    lab_ws_binder_class=&ws.binder_class;
    lab_ws_launch_id=domain_id;
}
void lab_ws_trace(unsigned code,uintptr_t arg,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned ids[]={0x2b8700d8,0x2b8700dc,0x2b870014,0x2b870018};
    EV_CHECK(ws.trace<4 && ids[ws.trace]==code && arg==(ws.trace<2?31:0) && !(b|c|d));
    ws.trace++;
}
void *lab_ws_alloc(void *owner) {
    if(owner==&ws.option) return &ws.options;
    if(owner==&ws.owner) return &ws.workspace;
    if(owner==&ws.dict_class) return &ws.dict;
    if(owner==&ws.id_class) return &ws.id;
    if(owner==&ws.def_class) return &ws.definition;
    if(owner==&ws.substrate_class) return &ws.substrate;
    if(owner==&ws.binder_class) return &ws.binder;
    __builtin_trap();
}
void *lab_ws_super(void **pair,const char *sel) {
    EV_CHECK(sel==lab_kit_init_sel && ((pair[0]==&ws.options && pair[1]==&ws.option) ||
             (pair[0]==&ws.workspace && pair[1]==&ws.owner)));
    *(void **)pair[0]=pair[1];
    return pair[0];
}
void lab_ws_strong(void **slot,void *value) {
    EV_CHECK(!*slot && ((slot==&ws.options.queue && value==&ws.fence) ||
             (slot==&ws.options.delegate && value==lab_ev_app)));
    *slot=value;
}
void *lab_ws_fence(void *owner) {
    EV_CHECK(owner && owner==lab_ws_app_class);
    return &ws.fence;
}
void lab_ws_lock(void *mutex) {
    EV_CHECK(mutex==&lab_ws_mutex && !ws.locked && !lab_ws_started && ws.trace==1);
    ws.locked=true;
}
void *lab_ws_couple(void *owner) {
    EV_CHECK(owner==lab_ws_coupler && ws.locked && lab_ws_started);
    return owner;
}
unsigned lab_ws_kind(void *object,void *owner) {
    return object==owner && (object==&ws.coupler || object==&ws.substrate_class);
}
unsigned lab_ws_subclass(void *obj,void *cmd,void *owner) {
    (void)cmd;
    return lab_ws_kind(obj,owner);
}
void *lab_ws_quality(void *client) {
    EV_CHECK(client==&ws.client);
    return &ws.quality;
}
void *lab_ws_serial(void *owner,void *cmd,const char *label,void *quality) {
    (void)cmd;
    EV_CHECK(owner==&ws.serial_class && label==lab_ws_label && quality==&ws.quality);
    return &ws.serial;
}
void *lab_ws_domain(void *owner) {
    EV_CHECK(owner==&ws.owner);
    return &ws.domain;
}
void *lab_ws_list(void *domain) {
    EV_CHECK(domain==&ws.domain);
    return &ws.ids;
}
unsigned lab_ws_contains(void *ids,void *cmd,const char *name) {
    (void)cmd;
    EV_CHECK(ids==&ws.ids && name==domain_id);
    return 1;
}
void *lab_ws_launch(void *owner) {
    EV_CHECK(owner==&ws.owner && ws.locked && !ws.started);
    ws.started=true;
    return &ws.workspace;
}
void lab_ws_unlock(void *mutex) {
    EV_CHECK(mutex==&lab_ws_mutex && ws.locked && ws.started);
    ws.locked=false;
}
ClassRecord *lab_ws_done(void) {
    EV_CHECK(!ws.locked && ws.trace==4 && lab_ev_collections[2]==&ws.workspace &&
             ws.workspace.delegate==lab_ev_app && ws.workspace.queue==&ws.fence &&
             ws.workspace.serial==&ws.serial && ws.workspace.dictionary==&ws.dict &&
             lab_ws_monitor(&ws.options)==1 && lab_ws_endpoint(&ws.options)==1 &&
             (uintptr_t)ev_slot(176)==(UINT64_C(1)<<33));
    return kit.principal;
}
void lab_ws_property(WSDefinition *def,void *cmd,void *value,unsigned offset) {
    (void)cmd;
    EV_CHECK(def==&ws.definition && offset==8*(ws.bindings+1) && offset<=24);
    if(offset<=24) memcpy((char *)def+offset,&value,8);
    ws.bindings++;
}
unsigned lab_ws_is_id(WSIdentity *id) { return id==&ws.id && lab_ws_idvalid(id); }
unsigned lab_ws_is_client(void *p) { return p==&ws.app; }
unsigned lab_ws_is_spec(void *p) { return p==&ws.spec; }

WSScene *lab_ws_scene_super(void **pair,const char *sel,void *session,void *options) {
    EV_CHECK(pair[0]==&ws.scene && pair[1]==lab_ws_scene_class && session==&ws.session &&
             options==&ws.connection && sel==lab_ws_init_name && !ws.allocated);
    ws.allocated=true;
    ws.scene.isa=lab_ws_scene_class;
#ifdef LAB_SCENE_SPACE
    ca_root_scene(&ws.scene);
#endif
    return &ws.scene;
}
void *lab_ws_spec(void *options) {
    EV_CHECK(options==&ws.connection);
    return ws.definition.spec;
}
void *lab_ws_fb(WSScene *scene) {
    EV_CHECK(scene==&ws.scene && ws.allocated);
    return &ws.definition;
}
void *lab_ws_settings(void *record) {
    EV_CHECK(record==&ws.definition);
    return &ws.settings;
}
unsigned lab_ws_ui(void *settings) { return settings==&ws.settings; }
uintptr_t lab_ws_reasons(void *settings) {
    EV_CHECK(settings==&ws.settings);
    return 0;
}
void lab_ws_configure(void *owner,void *cmd,uintptr_t reasons) {
    (void)cmd;
    EV_CHECK(owner==lab_ev_mux_owner && !reasons);
    ws.configured=true;
}
void *lab_ws_substrate(void *spec) {
    EV_CHECK(spec==&ws.spec && ws.configured);
    return &ws.substrate_class;
}
void *lab_ws_bind_scene(void *receiver,void *cmd,void *record) {
    (void)cmd;
    EV_CHECK(receiver==&ws.substrate && record==&ws.definition);
    return receiver;
}
void *lab_ws_bind_surface(void *receiver,void *cmd,void *substrate) {
    (void)cmd;
    EV_CHECK(receiver==&ws.binder && substrate==&ws.substrate);
#ifdef LAB_SCENE_HOLDER
    ws.binder.isa=lab_ws_binder_class;
    EV_CHECK(!ws.weak_slot && !ws.binder.holder);
#endif
    return receiver;
}
#ifdef LAB_SCENE_HOLDER
WSScene *lab_ws_store_holder(WSScene **slot,WSScene *scene) {
    if(slot!=&ws.binder.holder || scene!=&ws.scene || !ws.allocated ||
       scene->fields[43]!=&ws.binder || !scene->fields[38] || ws.weak_slot || *slot) {
        EV_CHECK(false);
        return NULL;
    }
    ws.weak_slot=slot;
    *slot=scene;
    return scene;
}
static void ws_end_scene(WSScene *scene) {
    if(ws.weak_slot && *ws.weak_slot==scene) {
        *ws.weak_slot=NULL;
        ws.weak_slot=NULL;
    }
    ws.allocated=false;
}
#endif
void *lab_ws_space(WSScene *scene) {
    EV_CHECK(scene==&ws.scene && scene->fields[43]==&ws.binder);
#ifdef LAB_SCENE_SPACE
    return scene->fields[38];
#else
    return &ws.space;
#endif
}
static WSRect ws_panel_bounds(void) {
#ifdef LAB_COMPOSITION
    if(ca.orientation>2) return (WSRect){0,0,2436,1125};
#endif
    return (WSRect){0,0,1125,2436};
}
WSRect lab_ws_bounds(void *space) {
#ifdef LAB_SCENE_SPACE
    EV_CHECK(space==&coords.space);
    return lab_ca_space_bounds(space);
#else
    EV_CHECK(space==&ws.space);
    return ws_panel_bounds();
#endif
}
WSWindow *lab_ws_frame(WSWindow *window,void *cmd,void *debug,WSScene *scene,WSRect rect) {
    (void)cmd;
    WSRect expected=ws_panel_bounds();
    EV_CHECK(!ws.attached && !debug && scene==&ws.scene && window==&ws.window &&
             rect.x==0 && rect.y==0 && rect.width==expected.width && rect.height==expected.height);
    window->scene=scene;
    window->frame=rect;
    ws.attached=true;
    return window;
}
unsigned lab_ws_sdk(uint64_t version) {
    EV_CHECK(version==((UINT64_C(13)<<48)|2));
    return 1;
}
unsigned lab_ws_main(void) { return 1; }
unsigned lab_ws_hidden(WSWindow *win) {
    EV_CHECK(win==&ws.window && ws.attached);
    return !ws.shown;
}
void lab_ws_show(WSWindow *win) {
    EV_CHECK(win==&ws.window && ws.attached && !ws.shown);
    ws.shown=true;
}
void lab_ws_order(WSWindow *win,void *cmd,unsigned hidden) {
    (void)cmd;
    EV_CHECK(win==ws.key && ws.shown && !hidden);
    ws.orders++;
}
void *lab_ws_evaluator(void *cls) {
    EV_CHECK(cls==&lab_ws_evaluator_class);
    return &ws.evaluator;
}
WSWindow *lab_ws_current(void *eval) {
    EV_CHECK(eval==&ws.evaluator);
    return ws.key;
}
void lab_ws_key(WSWindow *win) {
    EV_CHECK(!ws.key && ws.shown && win==&ws.window);
    ws.key=win;
}
static int ws_connect(void) {
    REQUIRE(ws.started && ws.workspace.delegate==lab_ev_app && !ws.locked);
#ifdef LAB_COMPOSITION
    REQUIRE(ca_launch());
#endif
    REQUIRE(!lab_ws_makeid(&ws.id_class,NULL,NULL,domain_id,domain_id));
    WSIdentity *id=lab_ws_makeid(&ws.id_class,NULL,scene_id,domain_id,domain_id);
    REQUIRE(id==&ws.id && lab_ws_identifier(id)==scene_id && id->workspace==domain_id);
    WSDefinition *def=lab_ws_newdef(&ws.def_class);
    REQUIRE(def==&ws.definition);
    lab_ws_setIdentity(def,NULL,id);
    lab_ws_setClientIdentity(def,NULL,&ws.app);
    REQUIRE(!lab_ws_valid(def));
    lab_ws_setSpecification(def,NULL,&ws.spec);
    REQUIRE(lab_ws_valid(def) && lab_ws_identity(def)==id &&
            lab_ws_clientIdentity(def)==&ws.app && lab_ws_specification(def)==&ws.spec);
    WSScene *scene=lab_ws_scene(&ws.scene,lab_ws_init_name,&ws.session,&ws.connection);
    REQUIRE(scene==&ws.scene && scene->isa && class_getInstanceSize(scene->isa)==sizeof(*scene));
#ifdef LAB_COMPOSITION
    REQUIRE(ca_metrics_ready(scene));
#ifdef LAB_SCENE_SPACE
    REQUIRE(ca_space_ready(scene));
#ifdef LAB_SCENE_HOLDER
    REQUIRE(ws.binder.isa==lab_ws_binder_class && ws.weak_slot==&ws.binder.holder &&
            ws.binder.holder==scene && scene->fields[43]==&ws.binder);
#endif
#endif
#endif
    ws.window.isa=lab_proxy_class("UIWindow");
    REQUIRE(ws.window.isa && class_getInstanceSize(ws.window.isa)==sizeof(ws.window));
    WSWindow *win=lab_ws_win(&ws.window,NULL,scene);
    REQUIRE(win==&ws.window && win->scene==scene);
    lab_ws_visible(win);
    lab_ws_visible(win);
    REQUIRE(ws.key==win && ws.orders==1 && !bad);
#ifdef LAB_SPLASH
    REQUIRE(dp_finish());
#ifdef LAB_BUTTONS
    REQUIRE(hb_finish());
#ifdef LAB_RESTART
    REQUIRE(rs_finish());
#ifdef LAB_APPEARANCE
    REQUIRE(ap_finish());
#ifdef LAB_PREFERENCES
    REQUIRE(pf_finish());
#ifdef LAB_POLICY
    REQUIRE(gp_finish());
#ifdef LAB_ALERTS
    REQUIRE(ma_finish());
#ifdef LAB_NOTIFICATION_CENTER
    REQUIRE(nc_finish());
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
    return 1;
}
static int ws_deliver(unsigned index) {
    REQUIRE(ws.key==&ws.window && ws.key->scene==&ws.scene && ws.shown && ws.updates==index);
    REQUIRE(index<2);
    ws.frames[ws.updates++]=index;
    return 1;
}
#ifdef LAB_VISIBILITY
#include "scene_visibility.h"
#endif
static int ws_close(void) {
    REQUIRE(ws.updates==2 && ws.attached && ws.bindings==3 && !bad);
    // Queue mode already serviced both updates in the guest loop. Earlier
    // workloads drain their two frames here before disconnecting the window.
#ifdef LAB_SCENE_QUEUE
    REQUIRE(lifecycle_complete());
#elif defined(LAB_VISIBILITY)
    REQUIRE(scene_visibility(kit.runs==4 && lab_display_owner));
#else
    if(kit.runs==4 && lab_display_owner) {
        REQUIRE(lab_window_open());
        for(unsigned i=0;i<ws.updates;i++) REQUIRE(lab_window_present(ws.frames[i]));
        say("WINDOW owner submitted 2 IOSurface swaps\n");
    }
#ifdef LAB_COMPOSITION
    else for(unsigned i=0;i<ws.updates;i++) REQUIRE(lab_compose(ws.frames[i],ca.orientation,NULL));
#endif
#endif
#ifdef LAB_COMPOSITION
    REQUIRE((ws.window.frame.width>ws.window.frame.height)==(ca.orientation>2));
#endif
    ws.key=NULL;
    ws.window.scene=NULL;
#ifdef LAB_SCENE_SPACE
    REQUIRE(ca_space_close());
#endif
#ifdef LAB_SCENE_HOLDER
    REQUIRE(ws.allocated && ws.binder.holder==&ws.scene && ws.weak_slot==&ws.binder.holder);
    ws_end_scene(&ws.scene);
    REQUIRE(!ws.binder.holder && !ws.weak_slot && !ws.allocated);
#endif
    ws.attached=ws.shown=false;
    lab_ws_started=0;
    return 1;
}
static void ws_report(void) {
    say("LIBKERNEL SB workspace 4 delegates, 4 queues, 4 scene definitions, 4 incomplete rejected\n");
    say("LIBKERNEL SB window 4 scenes, 4 key windows, 8 events, 2 queued frames\n");
#ifdef LAB_COMPOSITION
    ca_report();
#ifdef LAB_SCENE_SPACE
    say("LIBKERNEL SB coordinate space 4 scene stores, 4 settings bounds, 4 window frames\n");
#ifdef LAB_SCENE_HOLDER
    say("LIBKERNEL SB binder 4 weak scene holders, 4 cleared at teardown\n");
#ifdef LAB_VISIBILITY
    say("LIBKERNEL SB visibility 4 foreground frames, 8 deferred requests, 4 resumed frames\n");
#ifdef LAB_SCENE_QUEUE
    say("LIBKERNEL SB lifecycle queue 32 deliveries, 24 transitions, 8 duplicates ignored\n");
#endif
#endif
#endif
#endif
#ifdef LAB_CONTROLLER
    st_report();
#ifdef LAB_SPLASH
    dp_report();
#ifdef LAB_BUTTONS
    hb_report();
#ifdef LAB_RESTART
    rs_report();
#ifdef LAB_APPEARANCE
    ap_report();
#ifdef LAB_PREFERENCES
    pf_report();
#ifdef LAB_POLICY
    gp_report();
#ifdef LAB_ALERTS
    ma_report();
#ifdef LAB_NOTIFICATION_CENTER
    nc_report();
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
}
