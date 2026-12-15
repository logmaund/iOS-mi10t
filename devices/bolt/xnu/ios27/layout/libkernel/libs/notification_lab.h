// The bootstrap and service endpoints are local fixtures. The channel owns
// one real XNU receive right until the original cancellation block runs.
typedef struct NCChannel {
#ifdef __arm64e__
    void * __ptrauth(2,1,27361) isa;
    uintptr_t flags;
    void (* __ptrauth(0,1,0) invoke)(struct NCChannel *,uintptr_t,void *,int);
#else
    void *isa;
    uintptr_t flags;
    void (*invoke)(struct NCChannel *,uintptr_t,void *,int);
#endif
    void *descriptor,*owner;
    Port port;
} NCChannel;
_Static_assert(offsetof(NCChannel,port)==40,"Channel capture layout");
extern void lab_nc_start(void *),lab_nc_destruct(void *),lab_nc_done(void *,void *,void *);
extern void lab_nc_event(NCChannel *,uintptr_t,void *,int);
extern void *lab_nc_menu(void *),*lab_nc_state(void *),*lab_nc_store(void *),*lab_nc_scenes(void *);
const int lab_nc_center_offset=1424,lab_nc_focus_offset=2208,lab_nc_scenes_offset=1856,
          lab_nc_service_offset=1280,lab_nc_suppress_offset=2224,lab_nc_menu_offset=1024,lab_nc_state_offset=1072;
const char lab_nc_name[]="com.apple.SBUserNotification",lab_nc_label[]="SBUserNotificationCenter",
    lab_nc_domain[]="KeyboardArbiter",lab_nc_graph[]="DeferringGraph",
    lab_nc_queue_name[]="com.apple.SpringBoard.SBKeyboardFocusService.serviceQueue",
    lab_nc_title[]="SpringBoard - KeyboardSuppressionManager",
    lab_nc_state_name[]="com.apple.springboard.statedump";
const char *lab_nc_note,**lab_nc_menu_cell;
void *lab_nc_default_center,*lab_nc_lane;
Port *lab_nc_bootstrap,*lab_nc_task;
char lab_nc_descriptor;
#define NC_CLASSES(X) X(center) X(focus) X(service) X(suppress) X(menu) X(state) X(provider) X(policy) \
    X(extra) X(pipeline) X(array) X(factory) X(coalition) X(uikit) X(resolver) X(listener) X(dict) \
    X(text) X(auth) X(server)
#define NC_DECLARE(key) void *lab_nc_##key##_class;
NC_CLASSES(NC_DECLARE)
#undef NC_DECLARE
static struct {
    void *center[4],*failed[4],*focus[37],*service[9],*resolver[3],*suppress[4],*menu[2],*state[2];
    char provider,policy,extra,pipeline,array,factory,coalition,uikit,listenerFactory,queue,listener;
    char dict,record,auth[2],server,lane,objects[2];
    const char *menu_name;
    MASet pending;
    NCChannel channel;
    Port bootstrap,task,port;
    unsigned checkins,connected,dropped,removed,empty,cleared,traces,features,pipelines,delegates;
    unsigned linked,activated,destroyed,auths,requirements,registered;
} nc;

static void nc_prepare(void) {
    memset(&nc,0,sizeof(nc));
#define NC_INIT(key) lab_nc_##key##_class=&lab_nc_##key##_class;
    NC_CLASSES(NC_INIT)
#undef NC_INIT
#undef NC_CLASSES
    lab_nc_default_center=&lab_ma_center_class;
    lab_nc_note="SBUserNotificationDoneNotification";
    nc.menu_name="com.apple.springboard.menu-bar-service.toggle-visibility";
    lab_nc_menu_cell=&nc.menu_name;
    lab_nc_lane=&nc.lane;
    nc.bootstrap=1;
    nc.task=self_task();
    lab_nc_task=&nc.task;
    lab_nc_bootstrap=&nc.bootstrap;
    EV_CHECK(nc.task && !ev_slot(1424) && !ev_slot(2208) && !ev_slot(1280) && !ev_slot(2224) &&
             !ev_slot(1024) && !ev_slot(1072));
}

void *lab_nc_alloc(void *cls) {
#define NC_OBJECT(key,obj) if(cls==lab_nc_##key##_class) return nc.obj;
    NC_OBJECT(center,center) NC_OBJECT(focus,focus) NC_OBJECT(service,service)
    NC_OBJECT(suppress,suppress) NC_OBJECT(resolver,resolver)
#undef NC_OBJECT
#define NC_TOKEN(key,obj) if(cls==lab_nc_##key##_class) return &nc.obj;
    NC_TOKEN(provider,provider) NC_TOKEN(extra,extra) NC_TOKEN(policy,policy) NC_TOKEN(pipeline,pipeline)
    NC_TOKEN(factory,factory) NC_TOKEN(coalition,coalition) NC_TOKEN(uikit,uikit)
    NC_TOKEN(listener,listenerFactory) NC_TOKEN(dict,dict)
#undef NC_TOKEN
    EV_CHECK(false);
    return NULL;
}
void *lab_nc_super(void **args,const char *sel) {
    void *obj=args[0],*cls=args[1];
    EV_CHECK(sel==lab_kit_init_sel && ((obj==nc.center && cls==lab_nc_center_class) ||
        (obj==nc.resolver && cls==lab_nc_resolver_class) || (obj==nc.service && cls==lab_nc_service_class) ||
        (obj==nc.suppress && cls==lab_nc_suppress_class) || (obj==nc.menu && cls==lab_nc_menu_class) ||
        (obj==nc.state && cls==lab_nc_state_class)));
    return obj;
}
int lab_nc_checkin(Port bootstrap,const char *name,Port *out,uint64_t flags) {
    EV_CHECK(bootstrap==nc.bootstrap && name==lab_nc_name && !*out && !flags && nc.checkins<2);
    if(nc.checkins++) return 1;
    EV_CHECK(ev_slot(1424)==nc.center && nc.center[1]==st.app && !nc.center[3]);
    nc.port=allocate_port();
    EV_CHECK(nc.port);
    *out=nc.port;
    return !nc.port;
}
void *lab_nc_channel(const char *name,void *lane,NCChannel *block) {
    EV_CHECK(name==lab_nc_label && lane==&nc.lane && block->owner==nc.center &&
             block->isa==lab_ev_stack && block->flags==lab_ev_block_flags &&
             block->invoke==lab_nc_event && block->descriptor==&lab_nc_descriptor &&
             block->port==nc.port && nc.port && !nc.channel.owner);
    // Copy each signed pointer at its destination address.
    nc.channel.isa=block->isa;
    nc.channel.flags=block->flags;
    nc.channel.invoke=block->invoke;
    nc.channel.descriptor=block->descriptor;
    nc.channel.owner=block->owner;
    nc.channel.port=block->port;
    return &nc.channel;
}
void lab_nc_connect(NCChannel *channel,Port port,Port send,void *checkin) {
    EV_CHECK(channel==&nc.channel && channel==nc.center[3] && port==nc.port && !send && !checkin &&
             nc.checkins==1 && !nc.connected);
    nc.connected++;
    channel->invoke(channel,1,NULL,0);
    EV_CHECK(!nc.dropped);
}
int lab_nc_drop(Port task,Port port,unsigned right,int delta) {
    EV_CHECK(task==nc.task && port==nc.port && port && right==RECEIVE && delta==-1 && !nc.dropped);
    if(bad) return 1;
    int rc=drop_receive(port);
    EV_CHECK(!rc);
    nc.dropped++;
    return rc;
}
void *lab_nc_object(void *note) {
    EV_CHECK(nc.removed<2 && note==nc.objects+nc.removed);
    return note;
}
void lab_nc_remove(void *center,void *cmd,void *owner,const char *name,void *obj) {
    EV_CHECK(center==&ma.center && owner==nc.center && name==lab_nc_note &&
             nc.removed<2 && obj==nc.objects+nc.removed && lab_ma_contains_item(&nc.pending,NULL,obj));
    nc.removed++;
}
void lab_nc_empty(void) {
    EV_CHECK(!nc.center[2] && !nc.pending.count && nc.removed==2);
    nc.empty++;
}
void lab_nc_clear(void **slot,void *value) {
    EV_CHECK(!value && nc.cleared<3 && slot==nc.center+3-nc.cleared);
    if(!nc.cleared) {
        EV_CHECK(*slot==&nc.channel && !nc.dropped);
        nc.channel.invoke(&nc.channel,8,NULL,0);
        nc.channel.owner=NULL;
    } else EV_CHECK(*slot==(nc.cleared==1?NULL:st.app));
    *slot=NULL;
    nc.cleared++;
}
void lab_nc_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    EV_CHECK(nc.connected && nc.traces<2 && code==(nc.traces?0x2b844f80:0x2b8450e4) && !(a|b|c|d));
    nc.traces++;
}

// Scene provider and listener endpoints remain private to the launch pass.
unsigned lab_nc_feature(const char *domain,const char *feature) {
    EV_CHECK(domain==lab_nc_domain && feature==lab_nc_graph && nc.traces==2 && !nc.features);
    nc.features++;
    return ca.pass&1;
}
void *lab_nc_policy(void *obj,void *cmd,void *provider) {
    EV_CHECK(obj==&nc.policy && provider==&nc.provider);
    return obj;
}
void *lab_nc_array(void *cls,void *cmd,void **values,unsigned count) {
    EV_CHECK(cls==lab_nc_array_class && count==2 && values[0]==&nc.policy && values[1]==&nc.extra);
    return &nc.array;
}
void *lab_nc_pipeline(void *obj,void *cmd,void *array) {
    EV_CHECK(obj==&nc.pipeline && array==&nc.array && !(ca.pass&1));
    nc.pipelines++;
    return obj;
}
void *lab_nc_dependencies(void *obj,void *cmd,void *policy,void *factory,void *coalition,void *provider,
                          void *scene,void *ui,void *navigator) {
    EV_CHECK(obj==nc.focus && policy==((ca.pass&1)?NULL:&nc.pipeline) && factory==&nc.factory &&
             coalition==&nc.coalition && provider==&nc.provider && scene==rs.scene && ui==&nc.uikit && !navigator);
    return obj;
}
void lab_nc_delegate(void *target,void *cmd,void *delegate) {
    EV_CHECK(target==((ca.pass&1)?NULL:&nc.extra) && delegate==nc.focus);
    if(target) nc.delegates++;
}
void lab_nc_link(void **slot,void *obj) {
    EV_CHECK(slot==nc.resolver+1 && !*slot && obj==ev_slot(1856));
    *slot=obj;
    nc.linked++;
}
void *lab_nc_queue(const char *name,void *attr,unsigned qos,int relative) {
    EV_CHECK(name==lab_nc_queue_name && !attr && qos==25 && !relative);
    return &nc.queue;
}
void *lab_nc_listener(void *factory,void *cmd,void *delegate,void *queue) {
    EV_CHECK(factory==&nc.listenerFactory && delegate==nc.service && queue==&nc.queue);
    return &nc.listener;
}
void lab_nc_activate(void *listener) {
    EV_CHECK(listener==&nc.listener && nc.service[3]==listener && nc.service[7]==&nc.queue);
    nc.activated++;
}
void *lab_nc_weak(void **slot,void *value) {
    EV_CHECK(value==nc.suppress);
    return *slot=value;
}
void lab_nc_copy(void **slot,void **src) { lab_nc_weak(slot,*src); }
void lab_nc_destroy(void **slot) {
    EV_CHECK(*slot==nc.suppress);
    nc.destroyed++;
    *slot=NULL;
}
const char *lab_nc_format(void *cls,void *cmd,const char *format) {
    EV_CHECK(cls==lab_nc_text_class && format==lab_nc_title);
    return format;
}
void lab_nc_diagnostic(GPBlock *block,void *arg) { EV_CHECK(false); }
void *lab_nc_record(void *lane,const char *name,GPBlock *block) {
    EV_CHECK(lane==&nc.lane && name==lab_nc_title && block->owner==nc.suppress && block->isa==lab_ev_stack &&
             block->flags==lab_ev_block_flags && block->descriptor==&lab_nc_descriptor &&
             block->invoke==lab_nc_diagnostic);
    return &nc.record;
}
// Record the two initializer arguments only. No client authentication occurs.
void *lab_nc_new_menu(void *cls) {
    EV_CHECK(cls==lab_nc_menu_class);
    return lab_nc_menu(nc.menu);
}
void *lab_nc_new_state(void *cls) {
    EV_CHECK(cls==lab_nc_state_class);
    return lab_nc_state(nc.state);
}
void *lab_nc_auth(void *cls) {
    EV_CHECK(cls==lab_nc_auth_class && nc.auths<2);
    return nc.auth+(nc.auths++%2);
}
void *lab_nc_entitlement(void *obj,void *cmd,const char *name) {
    EV_CHECK(nc.requirements<2 && obj==nc.auth+nc.requirements &&
             name==(nc.requirements?lab_nc_state_name:nc.menu_name));
    nc.requirements++;
    return obj;
}
void *lab_nc_server(void *cls) { EV_CHECK(cls==lab_nc_server_class); return &nc.server; }
void lab_nc_menu_delegate(void *server,void *cmd,void *obj) {
    EV_CHECK(server==&nc.server && obj==nc.menu && !nc.registered);
    nc.registered++;
}
void lab_nc_state_delegate(void *server,void *cmd,void *obj) {
    EV_CHECK(server==&nc.server && obj==nc.state && nc.registered==1);
    nc.registered++;
}
void lab_nc_last(void *obj,void *old) { EV_CHECK(obj==nc.state && !old); }

static int nc_finish(void) {
    REQUIRE(!bad && ev_slot(1424)==nc.center && nc.center[1]==st.app && !nc.center[2] &&
            nc.center[3]==&nc.channel && nc.connected==1 && !nc.dropped && nc.traces==2);
    lab_nc_start(nc.failed);
    REQUIRE(!bad && nc.checkins==2 && !nc.failed[3] && nc.connected==1);
    nc.center[2]=&nc.pending;
    for(unsigned i=0;i<2;i++) lab_ma_add(&nc.pending,NULL,nc.objects+i);
    lab_nc_done(nc.center,NULL,nc.objects);
    REQUIRE(nc.removed==1 && nc.pending.count==1 && nc.center[2]==&nc.pending && !nc.empty);
    lab_nc_done(nc.center,NULL,nc.objects+1);
    REQUIRE(nc.removed==2 && !nc.pending.count && !nc.center[2] && nc.empty==1);
    lab_nc_destruct(nc.center);
    REQUIRE(!bad && nc.cleared==3 && nc.dropped==1 && !nc.channel.owner && !nc.center[1] && !nc.center[3]);
    REQUIRE(ev_slot(2208)==nc.focus && nc.features==1 && nc.pipelines==!(ca.pass&1) && nc.delegates==nc.pipelines);
    REQUIRE(ev_slot(1280)==nc.service && nc.service[1]==nc.focus && nc.service[2]==nc.resolver &&
            nc.activated==1 && nc.linked==1 && lab_nc_store(nc.resolver)==lab_ev_app &&
            lab_nc_scenes(nc.resolver)==ev_slot(1856));
    REQUIRE(ev_slot(2224)==nc.suppress && nc.suppress[1]==rs.scene && nc.suppress[2]==&nc.dict &&
            nc.suppress[3]==&nc.record && nc.destroyed==2);
    REQUIRE(ev_slot(1024)==nc.menu && ev_slot(1072)==nc.state && nc.auths==2 && nc.requirements==2 &&
            nc.registered==2 && nc.menu[1]==nc.auth && nc.state[1]==nc.auth+1);
    ev_assign(1424,NULL);
    ev_assign(2208,NULL);
    ev_assign(1280,NULL);
    ev_assign(2224,NULL);
    ev_assign(1024,NULL);
    ev_assign(1072,NULL);
    return !bad;
}
static void nc_report(void) {
    say("LIBKERNEL SB user notifications 4 centers, 4 application links, 4 channels, 4 XNU receive rights released\n");
    say("LIBKERNEL SB user notifications 4 failed check-ins isolated, 8 completions, 4 collection releases\n");
    say("LIBKERNEL SB keyboard focus 4 coordinators, 2 pipelines, 2 deferring graphs, 4 scene stores\n");
    say("LIBKERNEL SB keyboard services 4 listener activations, 4 suppression monitors, 8 weak slots cleared\n");
    say("LIBKERNEL SB post-launch 4 menu bar delegates, 4 state dump delegates, 8 entitlement requests\n");
}
