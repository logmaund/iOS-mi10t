// Guest fixtures shared by the display, SplashBoard, application library and scene paths.
// Apple bodies are bound in splash_model.py. No live service or file operations.
typedef struct { void *items[4]; uintptr_t count,mutation; } DPList;
typedef struct { uintptr_t index; void **batch; uintptr_t *mutation; } DPCursor;
typedef struct { double width,height; } DPSize;
typedef struct { double radii[4]; } DPCorners;
typedef struct { void *isa,*config; DPSize size; void *corners; } DPModifier;
typedef struct { void *isa,*queue; unsigned lock,invalid; void *listener,*delegate; unsigned capable; } DPService;
_Static_assert(offsetof(DPService,capable)==40 && sizeof(DPModifier)==40,"scene object layouts");

extern void *lab_dp_main(void *),*lab_dp_getapp(void *),*lab_dp_placeholders(void *);
extern DPList *lab_dp_requests(void *,void *,STRecord *,void *,DPList *);
extern void lab_dp_start(void *),lab_dp_make(void),lab_dp_listen(STBlock *,void *);
extern void lab_dp_add(void *,void *,void *),lab_dp_remove(void *,void *,void *);
extern void lab_dp_addph(void *,void *,void *),lab_dp_removeph(void *,void *,void *);
extern void *lab_dp_host(void *),*lab_dp_mods(void *,const char *,void *,void *);
extern void lab_dp_event0(STBlock *,void *);
extern void lab_dp_event1(STBlock *,void *);
extern void lab_dp_event2(STBlock *,void *);
extern void lab_dp_event3(STBlock *,void *);
extern void lab_dp_event4(STBlock *,void *);
extern void lab_dp_event5(STBlock *,void *);
extern void lab_dp_event6(STBlock *,void *);
extern void lab_dp_event7(STBlock *,void *);

char lab_dp_display_class;
char lab_dp_splash_class;
char lab_dp_provider_class;
char lab_dp_observer_class;
char lab_dp_singleton_class;
char lab_dp_xb_class;
char lab_dp_center_class;
char lab_dp_array_class;
char lab_dp_device_class;
char lab_dp_edges_class;
char lab_dp_thread_class;
char lab_dp_dict_class;
char lab_dp_profile_class;
char lab_dp_host_class;
char lab_dp_service_class;
char lab_dp_queue_class;
char lab_dp_bootstrap_class;
char lab_dp_listener_class;
char lab_dp_plugin_class;
char lab_dp_corner_class;
char lab_dp_modifier_class;
char lab_dp_set_class;
char lab_dp_descriptor;
const char lab_dp_queue_name[]="com.apple.springboard.applibrary.observer";
const char lab_dp_rotation[]="_updateStatusBarOrientation";
const char lab_dp_service_id[]="com.apple.uis.scene-hosting-external-settings-modifier-service";
const char lab_dp_mod_sel[]="settingsModifiersForClientProcessIdentity:hostedBy:";
const int lab_dp_offsets[]={8,16,32};
uintptr_t lab_dp_token;
void *lab_dp_shared_host,*lab_dp_managers,*lab_dp_tables,*lab_dp_notification,*lab_dp_type_cell;
char lab_dp_attributes;

static struct {
    void *monitor[11],*provider[3],*splash[7],*observer[8],*host[2];
    DPList displays,defaults,output,pending,indexed;
    DPSize size[2],original[2];
    DPModifier modifier;
    DPService service;
    DPCorners corners;
    char primary,external,notification,center,device,edges,windows,switcher;
    char queue,hash,dict,profile,arguments[8],subscriber,listener,settings,mainqueue;
    char bootstrap,domains,domain,domain_id,manager,host_id,client_id,process,plugin,type,other;
    char display_id,set;
    void *members[2],*registered,*selected;
    unsigned rotation,traces,tables,captures,released,subscriptions,callbacks,insertions,removals;
    unsigned activated,listener_step,starts,process_case,display_checks,classic,edits;
} dp;

static void dp_prepare(void) {
    memset(&dp,0,sizeof(dp));
    lab_dp_token=0;
    lab_dp_shared_host=0;
    lab_dp_managers=&dp.manager;
    lab_dp_tables=&dp.hash;
    lab_dp_notification=&dp.notification;
    lab_dp_type_cell=&dp.type;
    dp.monitor[3]=&dp.displays;
    dp.displays.items[0]=&dp.external;
    dp.displays.items[1]=&dp.primary;
    dp.displays.count=2;
}
void *lab_dp_alloc(void *cls) {
    if(cls==&lab_dp_provider_class) return dp.provider;
    if(cls==&lab_dp_splash_class) return dp.splash;
    if(cls==&lab_dp_observer_class) return dp.observer;
    if(cls==&lab_dp_dict_class) return &dp.dict;
    if(cls==&lab_dp_service_class) return &dp.service;
    if(cls==&lab_dp_corner_class) return &dp.corners;
    if(cls==&lab_dp_modifier_class) return &dp.modifier;
    EV_CHECK(0);
    return 0;
}
void *lab_dp_super(void **pair,const char *sel) {
    void *obj=pair[0],*cls=pair[1],*old;
    memcpy(&old,obj,sizeof(old));
    EV_CHECK(!old && sel==lab_kit_init_sel &&
        ((obj==dp.provider && cls==&lab_dp_provider_class) || (obj==dp.splash && cls==&lab_dp_xb_class) ||
         (obj==dp.observer && cls==&lab_dp_observer_class) || (obj==dp.host && cls==&lab_dp_host_class) ||
         (obj==&dp.service && cls==&lab_dp_service_class) || (obj==&dp.modifier && cls==&lab_dp_modifier_class)));
    memcpy(obj,&cls,sizeof(cls));
    return obj;
}
// Limit each batch to one element to exercise the original refetch loops.
uintptr_t lab_dp_enum(DPList *list,void *cmd,DPCursor *cursor,void **buffer,uintptr_t capacity) {
    EV_CHECK((list==&dp.displays || list==&dp.pending || list==&dp.defaults) && capacity==16);
    if(bad || cursor->index>=list->count) return 0;
    cursor->mutation=&list->mutation;
    cursor->batch=buffer;
    *buffer=list->items[cursor->index++];
    return 1;
}
void *lab_dp_shared(void *cls) {
    EV_CHECK(cls==&lab_dp_display_class);
    return dp.monitor;
}
void *lab_dp_displays(void *list) {
    EV_CHECK(list==&dp.displays);
    return list;
}
unsigned lab_dp_root(void *item) {
    EV_CHECK(item==&dp.primary || item==&dp.external);
    dp.display_checks++;
    return item==&dp.primary;
}
unsigned lab_dp_main_display(void *item) {
    EV_CHECK(item==&dp.primary);
    return item==&dp.primary;
}
unsigned lab_dp_external(void *item) { return item==&dp.external; }
void *lab_dp_center(void *cls) {
    EV_CHECK(cls==&lab_dp_center_class);
    return &dp.center;
}
void lab_dp_observe_rotation(void *center,void *cmd,void *observer,const char *sel,void *name,void *obj) {
    EV_CHECK(center==&dp.center && observer==dp.splash && sel==lab_dp_rotation &&
             name==lab_dp_notification && !obj && !dp.rotation);
    dp.rotation++;
}
void lab_dp_orientation(void *obj) { EV_CHECK(obj==dp.splash && dp.rotation==1); dp.rotation++; }
void lab_dp_cleanup(void *obj) { EV_CHECK(obj==dp.splash && dp.rotation==2); dp.rotation++; }
void lab_dp_maintenance(void *obj) { EV_CHECK(obj==dp.splash && dp.rotation==3); dp.rotation++; }

void *lab_dp_empty(void *cls) {
    EV_CHECK(cls==&lab_dp_array_class);
    dp.output.count=0;
    return &dp.output;
}
unsigned lab_dp_family(void *record,void *cmd,unsigned family) {
    EV_CHECK(record==&st.records[1] && family==2);
    return 0;
}
unsigned lab_dp_false(void) { return 0; }
void *lab_dp_device(void *cls) { EV_CHECK(cls==&lab_dp_device_class); return &dp.device; }
uintptr_t lab_dp_idiom(void *device) { EV_CHECK(device==&dp.device); return 0; }
const char *lab_dp_bundle(STRecord *record) { return record->identifier; }
void *lab_dp_windows(void *app) { EV_CHECK(app==lab_ev_app && ws.key==&ws.window); return &dp.windows; }
void *lab_dp_embedded(void *windows) { EV_CHECK(windows==&dp.windows); return &ws.scene; }
void *lab_dp_switcher(void *scene) { EV_CHECK(scene==ws.window.scene); return &dp.switcher; }
unsigned lab_dp_treatment(void *switcher,void *cmd,void *app) {
    EV_CHECK(switcher==&dp.switcher && app==&st.records[1]);
    return 0;
}
unsigned lab_dp_classic(void *record) { EV_CHECK(record==&st.records[1]); return dp.classic; }
void *lab_dp_edges(void *cls,void *cmd,void *record) {
    EV_CHECK(cls==&lab_dp_edges_class && record==&st.records[1]);
    return &dp.edges;
}
void *lab_dp_insets(void *edges) { EV_CHECK(edges==&dp.edges); return 0; }
DPSize lab_dp_size(void *record,void *cmd,void *display) {
    EV_CHECK(record==&st.records[1] && display==dp.provider[2] && display==&dp.primary);
    WSRect rect=ws.window.frame;
    return (DPSize){rect.width,rect.height};
}
void lab_dp_resize(DPSize *request,void *cmd,DPSize size) {
    EV_CHECK(request==&dp.size[0] || request==&dp.size[1]);
    *request=size;
    dp.edits++;
}
void lab_dp_append(DPList *list,void *cmd,DPSize *request) {
    EV_CHECK(list==&dp.output && list->count<2 && request==&dp.size[list->count]);
    if(!bad) list->items[list->count++]=request;
}

// Keep all eight captures on the original initializer stack. Deliver a
// synchronous fixture event to each callback before its capture is destroyed.
unsigned lab_dp_thread(void *cls) { EV_CHECK(cls==&lab_dp_thread_class); return 1; }
void lab_dp_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    EV_CHECK(code==0x2b842ef0+4*dp.traces && !(a|b|c|d));
    dp.traces++;
}
void *lab_dp_queue(void *name,void *attr,void *target) {
    EV_CHECK(name==lab_dp_queue_name && !attr && target==&lab_dp_attributes);
    return &dp.queue;
}
void *lab_dp_table(void *cls,void *cmd,unsigned options) {
    EV_CHECK(cls==lab_dp_tables && options==512 && dp.tables<2);
    return bad?0:&dp.members[dp.tables++];
}
void *lab_dp_weak(void **slot,void *owner) {
    EV_CHECK(owner==dp.observer);
    dp.captures++;
    return *slot=owner;
}
void lab_dp_copy(void **slot,void **src) { lab_dp_weak(slot,*src); }
void lab_dp_destroy(void **slot) {
    EV_CHECK(*slot==dp.observer);
    *slot=0;
    dp.released++;
}
static void dp_event(unsigned i,void *obj,void *arg) {
    EV_CHECK(i==dp.callbacks && obj==dp.observer && arg==(i==7?(void *)1:&dp.arguments[i]));
    dp.callbacks++;
}
void lab_dp_deliver0(void *obj,void *cmd,void *arg) { dp_event(0,obj,arg); }
void lab_dp_deliver1(void *obj,void *cmd,void *arg) { dp_event(1,obj,arg); }
void lab_dp_deliver2(void *obj,void *cmd,void *arg) { dp_event(2,obj,arg); }
void lab_dp_deliver3(void *obj,void *cmd,void *arg) { dp_event(3,obj,arg); }
void lab_dp_deliver4(void *obj,void *cmd,void *arg) { dp_event(4,obj,arg); }
void lab_dp_deliver5(void *obj,void *cmd,void *arg) { dp_event(5,obj,arg); }
void lab_dp_deliver6(void *obj,void *cmd,void *arg) { dp_event(6,obj,arg); }
void lab_dp_deliver7(void *obj,void *cmd,void *arg) { dp_event(7,obj,arg); }
void *lab_dp_subscribe(void *library,void *cmd,STBlock *block) {
    unsigned i=dp.subscriptions++;
    EV_CHECK(library==&st.library && i<8 && block->owner==dp.observer && block->descriptor==&lab_dp_descriptor);
    if(!bad) block->invoke(block,i==7?(void *)1:&dp.arguments[i]);
    EV_CHECK(dp.callbacks==i+1);
    return block->owner;
}
void *lab_dp_all(void *library) {
    EV_CHECK(library==&st.library);
    for(unsigned i=0;i<4;i++) if(st.records[i].placeholder)
        dp.pending.items[dp.pending.count++]=&st.records[i];
    return &dp.pending;
}
void lab_dp_index(void *dict,void *cmd,STRecord *record,const char *key) {
    EV_CHECK(dict==&dp.dict && st_record(key)==record && dp.indexed.count<3);
    if(!bad) dp.indexed.items[dp.indexed.count++]=record;
}
void *lab_dp_values(void *dict) { EV_CHECK(dict==&dp.dict); return &dp.indexed; }
void *lab_dp_profile(void *cls) { EV_CHECK(cls==&lab_dp_profile_class); return &dp.profile; }
void lab_dp_register(void *profile,void *cmd,void *obj) {
    EV_CHECK(profile==&dp.profile && obj==dp.observer && !dp.registered);
    dp.registered=obj;
}
unsigned lab_dp_contains(void **table,void *cmd,void *member) {
    EV_CHECK(table==&dp.members[0] || table==&dp.members[1]);
    return *table==member;
}
void lab_dp_insert_member(void **table,void *cmd,void *member) {
    EV_CHECK(!*table && member);
    *table=member;
    dp.insertions++;
}
void lab_dp_remove_member(void **table,void *cmd,void *member) {
    EV_CHECK(*table==member && member);
    *table=0;
    dp.removals++;
}

// A guest-local, single-threaded bootstrap domain and listener.
void lab_dp_run_once(uintptr_t *token,void *body) {
    EV_CHECK(token==&lab_dp_token && !*token && body);
    lab_dp_make();
    *token=UINTPTR_MAX;
    dp.starts++;
}
void *lab_dp_create(void *cls) {
    EV_CHECK(cls==&lab_dp_host_class && !lab_dp_shared_host);
    return lab_dp_host(dp.host);
}
void lab_dp_publish(void *obj,void *old) {
    EV_CHECK(obj==dp.host && obj==lab_dp_shared_host && !old);
}
void *lab_dp_mainqueue(void *cls) { EV_CHECK(cls==&lab_dp_queue_class); return &dp.mainqueue; }
void *lab_dp_bootstrap(void *cls) { EV_CHECK(cls==&lab_dp_bootstrap_class); return &dp.bootstrap; }
void *lab_dp_domains(void *config,void *cmd,void *name) {
    EV_CHECK(config==&dp.bootstrap && name==lab_dp_service_id);
    return &dp.domains;
}
uintptr_t lab_dp_count(void *domains) { EV_CHECK(domains==&dp.domains); return 1; }
void *lab_dp_any(void *domains) { EV_CHECK(domains==&dp.domains); return &dp.domain; }
void *lab_dp_listener(void *cls,void *cmd,STBlock *block) {
    EV_CHECK(cls==&lab_dp_listener_class && block->invoke==lab_dp_listen && block->owner==&dp.domain &&
             block->descriptor==&lab_dp_descriptor);
    if(!bad) block->invoke(block,&dp.settings);
    return &dp.listener;
}
void *lab_dp_identifier(void *domain) { EV_CHECK(domain==&dp.domain); return &dp.domain_id; }
void lab_dp_setdomain(void *settings,void *cmd,void *id) {
    EV_CHECK(settings==&dp.settings && id==&dp.domain_id && !dp.listener_step);
    dp.listener_step++;
}
void lab_dp_setservice(void *settings,void *cmd,void *service) {
    EV_CHECK(settings==&dp.settings && service==lab_dp_service_id && dp.listener_step==1);
    dp.listener_step++;
}
void lab_dp_setdelegate(void *settings,void *cmd,void *service) {
    EV_CHECK(settings==&dp.settings && service==&dp.service && dp.listener_step==2);
    dp.listener_step++;
}
void lab_dp_activate(void *listener) {
    EV_CHECK(listener==&dp.listener && dp.listener_step==3 && !dp.activated);
    dp.activated++;
}
void lab_dp_lock(unsigned *slot) {
    EV_CHECK(slot==&dp.service.lock && !*slot);
    *slot=1;
}
unsigned lab_dp_responds(void *obj,void *sel) {
    EV_CHECK(obj==dp.host && sel==lab_dp_mod_sel && dp.service.lock);
    return 1;
}
void lab_dp_unlock(unsigned *slot) {
    EV_CHECK(slot==&dp.service.lock && *slot==1);
    *slot=0;
}

// Route same-process, regular-app, unrelated-bundle and eligible extension cases.
void *lab_dp_manager(void *cls) { EV_CHECK(cls==lab_dp_managers); return cls; }
unsigned lab_dp_pid(void *identity) { EV_CHECK(identity==&dp.host_id); return 42; }
void *lab_dp_forpid(void *manager,void *cmd,unsigned pid) {
    EV_CHECK(manager==lab_dp_managers && pid==42);
    return &dp.process;
}
void *lab_dp_process(void *manager,void *cmd,void *client) {
    EV_CHECK(manager==lab_dp_managers && client==&dp.client_id);
    return dp.process_case?(void *)&st.records[3]:&dp.process;
}
unsigned lab_dp_extension(void *process) {
    EV_CHECK(process==&st.records[3] && dp.process_case);
    return dp.process_case>1;
}
void *lab_dp_proxy(void *cls,void *cmd,const char *key) {
    EV_CHECK(cls==&lab_dp_plugin_class && st_record(key)==&st.records[3]);
    return &dp.plugin;
}
void *lab_dp_parent(void *plugin) { EV_CHECK(plugin==&dp.plugin); return &st.records[1]; }
void *lab_dp_type(void *parent) {
    EV_CHECK(parent==&st.records[1]);
    return dp.process_case==3?&dp.type:&dp.other;
}
unsigned lab_dp_equal(void *type,void *cmd,void *expected) {
    EV_CHECK(expected==&dp.type);
    return type==expected;
}
void *lab_dp_apps(void *app) { EV_CHECK(app==lab_ev_app); return ev_slot(2360); }
void *lab_dp_display_id(void *display) {
    EV_CHECK(display==&dp.primary);
    dp.selected=display;
    return &dp.display_id;
}
void *lab_dp_scene(void *windows,void *cmd,void *id) {
    EV_CHECK(id==&dp.display_id);
    return lab_dp_embedded(windows);
}
void *lab_dp_retain_display(void) { return dp.selected; }
uintptr_t lab_dp_mode(void *record) { EV_CHECK(record==&st.records[1]); return 1; }
DPCorners lab_dp_metrics(void *record) {
    EV_CHECK(record==&st.records[1]);
    return (DPCorners){{1,2,3,4}};
}
void *lab_dp_corners(void *obj,void *cmd,DPCorners corners) {
    EV_CHECK(obj==&dp.corners);
    dp.corners=corners;
    return obj;
}
void *lab_dp_single(void *cls,void *cmd,void *modifier) {
    EV_CHECK(cls==&lab_dp_set_class && modifier==&dp.modifier);
    return &dp.set;
}

static int dp_finish(void) {
    REQUIRE(!bad && dp.rotation==4 && dp.display_checks==2 && st.app[9]==dp.splash &&
            dp.splash[2]==&dp.primary && dp.splash[3]==dp.provider && lab_dp_getapp(dp.splash)==st.app &&
            dp.provider[1]==st.app && dp.provider[2]==&dp.primary);
    dp.displays.count=1;
    REQUIRE(!lab_dp_main(&lab_dp_display_class));
    dp.displays.count=2;

    REQUIRE(st.app[6]==dp.observer && dp.observer[1]==dp.splash && dp.observer[2]==&st.library &&
            dp.observer[4]==&dp.queue && dp.registered==dp.observer && dp.traces==2 &&
            dp.tables==2 && dp.subscriptions==8 && dp.callbacks==8 && dp.captures==9 && dp.released==9);
    REQUIRE(lab_dp_placeholders(dp.observer)==&dp.indexed && dp.indexed.count==3 &&
            dp.indexed.items[0]==&st.records[0] && dp.indexed.items[1]==&st.records[1] &&
            dp.indexed.items[2]==&st.records[3]);
    REQUIRE(dp.members[0]==st.app && !dp.members[1]);
    lab_dp_add(dp.observer,0,st.app);
    lab_dp_addph(dp.observer,0,0);
    lab_dp_addph(dp.observer,0,&dp.subscriber);
    lab_dp_addph(dp.observer,0,&dp.subscriber);
    REQUIRE(dp.insertions==2 && dp.members[1]==&dp.subscriber);
    lab_dp_removeph(dp.observer,0,0);
    lab_dp_removeph(dp.observer,0,&dp.subscriber);
    lab_dp_remove(dp.observer,0,st.app);
    REQUIRE(!dp.members[0] && !dp.members[1] && dp.removals==2);

    DPList *items=lab_dp_requests(dp.provider,0,&st.records[1],0,&dp.defaults);
    REQUIRE(items==&dp.output && !items->count);
    dp.defaults.count=2;
    for(unsigned i=0;i<2;i++) {
        dp.defaults.items[i]=&dp.size[i];
        dp.size[i]=dp.original[i]=(DPSize){320+i,480+i};
    }
    dp.classic=ca.pass==2 || ca.pass==4;
    items=lab_dp_requests(dp.provider,0,&st.records[1],0,&dp.defaults);
    REQUIRE(items==&dp.output && items->count==2 && dp.edits==2*dp.classic);
    for(unsigned i=0;i<2;i++) {
        REQUIRE(items->items[i]==&dp.size[i]);
        REQUIRE(dp.size[i].width==(dp.classic?ws.window.frame.width:dp.original[i].width));
        REQUIRE(dp.size[i].height==(dp.classic?ws.window.frame.height:dp.original[i].height));
    }
    REQUIRE(lab_dp_shared_host==dp.host && dp.host[1]==&dp.service && dp.service.delegate==dp.host &&
            dp.service.capable==1 && !dp.service.lock && dp.service.queue==&dp.mainqueue &&
            dp.service.listener==&dp.listener && dp.starts==1 && dp.activated==1);
    lab_dp_start(&lab_dp_singleton_class);
    REQUIRE(dp.starts==1 && dp.activated==1);
    dp.classic=1;
    for(dp.process_case=0;dp.process_case<4;dp.process_case++) {
        void *result=lab_dp_mods(dp.host,lab_dp_mod_sel,&dp.client_id,&dp.host_id);
        REQUIRE(result==(dp.process_case==3?&dp.set:0));
    }
    REQUIRE(dp.modifier.config==&dp.primary && dp.modifier.size.width==ws.window.frame.width &&
            dp.modifier.size.height==ws.window.frame.height && dp.modifier.corners==&dp.corners);
    for(unsigned i=0;i<4;i++) REQUIRE(dp.corners.radii[i]==i+1);
    REQUIRE(dp.display_checks==5 && st.lookups==7 && !st.locked && !bad);
    return 1;
}
static void dp_report(void) {
    say("LIBKERNEL SB display 4 main selections, 4 absent checks, 4 SplashBoard controllers\n");
    say("LIBKERNEL SB requests 4 empty lists, 8 default requests, 4 classic sizes\n");
    say("LIBKERNEL SB library 32 subscriptions, 32 callbacks, 12 indexed placeholders, 8 removals\n");
    say("LIBKERNEL SB hosting 4 listeners, 4 repeated starts, 4 modifiers, 12 negative cases\n");
}
