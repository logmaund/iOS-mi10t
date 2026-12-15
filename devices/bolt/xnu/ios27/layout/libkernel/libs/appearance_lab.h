#include "../../../mach/ports.h"
// Guest-owned state. All copied blocks have one launch of storage and their
// invoke pointers are assigned individually for address-dependent signatures.
extern Counter *lab_manager;
extern unsigned char lab_multi,lab_ephemeral;
extern void lab_ap_schedule_main(unsigned),lab_ap_start(void *),lab_ap_cancel(void *);
extern void lab_ap_update(STBlock *,void *),lab_ap_finish(STBlock *,void *),lab_ap_completion(STBlock *,void *);
extern unsigned lab_ap_receive(STFilter *,STRecord *),lab_ap_observing(void *);
extern void *lab_ap_observer(void *),*lab_ap_capture(void *),*lab_ap_remote(void *),*lab_ap_snapshot(void *);
extern void *lab_ap_supplement(void *),*lab_ap_window(void *),*lab_ap_token(void *),*lab_ap_publisher(void *);
extern double *lab_ap_date(void *);
extern void lab_ap_timeout(STBlock *,void *),lab_ap_layout(STBlock *,void *,void *),lab_ap_release(STBlock *,void *);
extern void *lab_ap_service_get(void *),*lab_ap_screen_get(void *),*lab_ap_capture_get(void *),*lab_ap_screens(void *);
extern void lab_ap_capture_set(void *,void *,void *);
extern const char *lab_ap_bundle(void *);
extern unsigned lab_ap_type(void *),lab_ap_multi(void *),lab_ap_login(void *);
extern void lab_ap_checkin(void *),lab_ap_ports(void);

const int lab_ap_bio_offset=1456,lab_ap_cap_offset=1680,lab_ap_user_offset=680;
const int lab_ap_root_offset=936,lab_ap_orientation_offset=928,lab_ap_queue_offset=952;
const int lab_ap_backlight_offset=968,lab_ap_screen_offset=976,lab_ap_service_offset=56;
const uintptr_t lab_ap_byref=UINT64_C(0x2020000000);
const double lab_ap_level_value=1115.0;
const double *lab_ap_level_cell;
const char lab_ap_use_case[]="ApplicationSnapshot",lab_ap_identifier_sel[]="initWithIdentifier:queue:";
const char lab_ap_queue_name[]="com.apple.screenshotservices.notifyqueue";
const char lab_ap_subsystem[]="com.apple.screenshotservices",lab_ap_category[]="Capture";
const char lab_ap_format_string[]="layout received elementCount=%lu firstBundleID=%@",lab_ap_missing[]="<nil>";
const char lab_ap_timeout_label[]="timeout (FrontBoard did not deliver initial layout)";
char lab_ap_bio_class,lab_ap_opt_class,lab_ap_cap_class,lab_ap_session_class,lab_ap_date_class;
char lab_ap_snapshot_class,lab_ap_remote_class,lab_ap_supplement_class,lab_ap_service_class;
char lab_ap_window_class,lab_ap_object_class,lab_ap_config_class,lab_ap_monitor_class;
char lab_ap_open_class,lab_ap_serial_class,lab_ap_root_class,lab_ap_orientation_class;
char lab_ap_string_class,lab_ap_user_class,lab_ap_legacy_class,lab_ap_descriptor,lab_ap_once_body;
void *lab_ap_colors,*lab_ap_service_id;
uintptr_t lab_ap_once_cell;
const char lab_ap_port0[]="com.apple.springboard.services";
const char lab_ap_port1[]="com.apple.springboard.blockableservices";
const char lab_ap_port2[]="com.apple.springboard.backgroundappservices";
unsigned *lab_ap_bootstrap_cell;
char lab_ap_table0,lab_ap_table2;
void lab_ap_handler0(void) { EV_CHECK(0); }
void lab_ap_handler2(void) { EV_CHECK(0); }
void lab_ap_watch_task(STBlock *b,void *arg) { EV_CHECK(0); }
typedef struct {
    const char *name;
    Port port;
    unsigned pad;
    uintptr_t size;
    void *table;
    void (*handler)(void);
    void *empty[2];
} APBinding;
APBinding lab_ap_binding0,lab_ap_binding1,lab_ap_binding2;
typedef struct { STBlock base; void *second; } APPair;
typedef struct APFlag { void *isa; struct APFlag *forward; uintptr_t flags; unsigned char done; } APFlag;
typedef struct { STBlock base; void *group; APFlag *flag; } APRelease;
_Static_assert(sizeof(APBinding)==56 && sizeof(APFlag)==32 && offsetof(APRelease,flag)==48,"guest layouts");
static struct {
    void *bio[5],*options[7],*cap[14],*window[123],*server[8],*session[14];
    void *snapshot[2],*remote[2],*supplement[2];
    char biome,device,display,appearance,publisher,token,error,completion,colors,clear,purple;
    char endpoint,root,orientation,layer,attributes,queue,serial,service_id,object,group,config,monitor;
    char layout,background,message,user;
    STRecord event;
    STFilter receive;
    STBlock completion_block,layout_block,timeout,watch;
    APPair pending;
    APRelease release;
    APFlag flag;
    DPList elements;
    double timestamp,date;
    void *stakeholder;
    unsigned subscriptions,canceled,errors,updates,queued,drained,weak_releases;
    unsigned window_steps,entered,left,scheduled,locked,attempts,disabled;
    unsigned traces,reads,bootstrap,rights,copied;
    Port ports[3];
    APBinding *bindings[3];
} ap;
static void ap_prepare(void) {
    memset(&ap,0,sizeof(ap));
    lab_ap_colors=&ap.colors;
    lab_ap_service_id=&ap.service_id;
    lab_ap_level_cell=&lab_ap_level_value;
    lab_ap_once_cell=0;
    ap.bindings[0]=&lab_ap_binding0;
    ap.bindings[1]=&lab_ap_binding1;
    ap.bindings[2]=&lab_ap_binding2;
    ap.bootstrap=1;
    lab_ap_bootstrap_cell=&ap.bootstrap;
    lab_ap_binding0=lab_ap_binding1=lab_ap_binding2=(APBinding){0};
    ap.timestamp=123456.25+ca.pass;
    ap.elements.count=ca.pass==1?0:ca.pass==4?2:1;
    ap.elements.items[0]=&st.records[1];
    ap.elements.items[1]=&st.records[3];
}
void *lab_ap_observer_new(void *cls) {
    EV_CHECK(cls==&lab_ap_bio_class);
    return lab_ap_observer(ap.bio);
}
void *lab_ap_capture_new(void *cls) {
    EV_CHECK(cls==&lab_ap_cap_class);
    return lab_ap_capture(ap.cap);
}
void *lab_ap_new(void *cls) {
    if(cls==&lab_ap_opt_class) return ap.options;
    if(cls==&lab_ap_session_class) return ap.session;
    if(cls==&lab_ap_snapshot_class) return lab_ap_snapshot(ap.snapshot);
    if(cls==&lab_ap_remote_class) return lab_ap_remote(ap.remote);
    if(cls==&lab_ap_supplement_class) return lab_ap_supplement(ap.supplement);
    if(cls==&lab_ap_window_class) return lab_ap_window(ap.window);
    if(cls==&lab_ap_service_class) return ap.server;
    if(cls==&lab_ap_root_class) return &ap.root;
    if(cls==&lab_ap_orientation_class) return &ap.orientation;
    EV_CHECK(cls==&lab_ap_object_class);
    return &ap.object;
}
void *lab_ap_super(void **pair,const char *cmd) {
    void **obj=pair[0];
    EV_CHECK(cmd==lab_kit_init_sel && !obj[0] &&
        ((obj==ap.bio && pair[1]==&lab_ap_bio_class) || (obj==ap.options && pair[1]==&lab_ap_opt_class) ||
         (obj==ap.cap && pair[1]==&lab_ap_cap_class) || (obj==ap.snapshot && pair[1]==&lab_ap_snapshot_class) ||
         (obj==ap.remote && pair[1]==&lab_ap_remote_class) || (obj==ap.supplement && pair[1]==&lab_ap_supplement_class) ||
         (obj==ap.window && pair[1]==&lab_ap_window_class) || (obj==ap.session && pair[1]==&lab_ap_session_class)));
    obj[0]=pair[1];
    return obj;
}
void *lab_ap_weak(void **slot,void *obj) {
    EV_CHECK(obj==ap.bio || obj==ap.window || obj==ap.cap || obj==lab_ev_app || !obj);
    return *slot=obj;
}
void lab_ap_copy(void **slot,void **src) { lab_ap_weak(slot,*src); }
void lab_ap_destroy(void **slot) {
    EV_CHECK(*slot==ap.bio || *slot==ap.window);
    *slot=0;
    ap.weak_releases++;
}
static void ap_copy_block(STBlock *dst,STBlock *src) {
    EV_CHECK(src->descriptor==&lab_ap_descriptor);
    dst->owner=src->owner;
    dst->invoke=src->invoke;
    dst->descriptor=src->descriptor;
}

void *lab_ap_biome(void) { return &ap.biome; }
void *lab_ap_device(void *obj) { EV_CHECK(obj==&ap.biome); return &ap.device; }
void *lab_ap_display(void *obj) { EV_CHECK(obj==&ap.device); return &ap.display; }
void *lab_ap_appearance(void *obj) { EV_CHECK(obj==&ap.display); return &ap.appearance; }
void lab_ap_nil(void **slot,void *value) { EV_CHECK(!*slot && !value); }
void *lab_ap_subscribe(void *obj,void *cmd,const char *use,void **options) {
    EV_CHECK(obj==&ap.appearance && use==lab_ap_use_case && options==ap.options &&
        (uintptr_t)options[1]==1 && !options[2] && !options[3] &&
        (uintptr_t)options[4]==1 && !options[5] && !options[6]);
    return &ap.publisher;
}
void *lab_ap_sink(void *obj,void *cmd,STBlock *completion,STFilter *receive) {
    EV_CHECK(obj==&ap.publisher && completion->invoke==lab_ap_completion && receive->invoke==lab_ap_receive &&
             completion->owner==ap.bio && receive->owner==ap.bio && !ap.subscriptions);
    ap_copy_block(&ap.completion_block,completion);
    ap.receive.invoke=receive->invoke;
    ap.receive.owner=receive->owner;
    ap.subscriptions++;
    return &ap.token;
}
void lab_ap_enqueue(void *queue,APPair *block) {
    EV_CHECK(queue==lab_lang_main && !lab_lang_pending() && ap.queued==ap.drained);
    unsigned step=block->base.invoke==lab_ap_finish;
    EV_CHECK(step?(block->base.owner==&ap.completion && block->second==ap.bio):
        (block->base.invoke==lab_ap_update && block->base.owner==ap.bio && block->second==&ap.event));
    ap_copy_block(&ap.pending.base,&block->base);
    ap.pending.second=block->second;
    ap.queued++;
    if(!bad) lab_ap_schedule_main(step);
}
void lab_ap_deliver(unsigned step) {
    EV_CHECK(lab_lang_running() && ap.pending.base.invoke==(step?lab_ap_finish:lab_ap_update));
    ap.pending.base.invoke(&ap.pending.base,0);
    ap.drained++;
}
double lab_ap_timestamp(void *event) { EV_CHECK(event==&ap.event && lab_lang_running()); return ap.timestamp; }
double *lab_ap_date_new(void *cls,void *cmd,double timestamp) {
    EV_CHECK(cls==&lab_ap_date_class && timestamp==ap.timestamp);
    ap.date=timestamp;
    return &ap.date;
}
void lab_ap_store_date(void **slot,void *value) {
    EV_CHECK(slot==ap.bio+2 && value==&ap.date && lab_lang_running());
    *slot=value;
    ap.updates++;
}
void *lab_ap_error(void *arg) {
    EV_CHECK(arg==&ap.completion && lab_lang_running());
    ap.errors++;
    return ca.pass==4?&ap.error:0;
}
void lab_ap_invalidate(void *token) {
    EV_CHECK(token==&ap.token && !ap.canceled);
    ap.canceled++;
}
static int ap_events(void) {
    REQUIRE(ev_slot(1456)==ap.bio && lab_ap_observing(ap.bio) && lab_ap_publisher(ap.bio)==&ap.publisher);
    lab_ap_start(ap.bio);
    REQUIRE(ap.subscriptions==1 && lab_ap_token(ap.bio)==&ap.token && !lab_ap_date(ap.bio));
    REQUIRE(ap.receive.invoke(&ap.receive,&ap.event) && lab_lang_pending() && !lab_ap_date(ap.bio));
    lab_lang_pump();
    REQUIRE(ap.updates==1 && lab_ap_date(ap.bio)==&ap.date && ap.date==ap.timestamp);
    if(ca.pass&1) lab_ap_cancel(ap.bio);
    else {
        ap.completion_block.invoke(&ap.completion_block,&ap.completion);
        REQUIRE(lab_lang_pending() && lab_ap_observing(ap.bio));
        lab_lang_pump();
    }
    REQUIRE(!lab_ap_observing(ap.bio) && !lab_ap_token(ap.bio) && ap.canceled==(ca.pass&1));
    REQUIRE(ap.errors==!(ca.pass&1) && !ap.receive.invoke(&ap.receive,&ap.event));
    return !bad && !lab_lang_pending() && ap.queued==ap.drained && ap.queued==1+ap.errors;
}

// A detached screenshot window. Keep the snapshot backend and Recap inactive.
unsigned lab_ap_off(void) { ap.disabled++; return 0; }
void *lab_ap_endpoint(void *cls) { EV_CHECK(cls==&lab_ap_open_class); return &ap.endpoint; }
void *lab_ap_serial(void *cls,void *cmd,void *queue) {
    EV_CHECK(cls==&lab_ap_serial_class && queue==lab_lang_main);
    return &ap.serial;
}
void *lab_ap_service_super(void **pair,const char *sel,void *identifier,void *serial) {
    EV_CHECK(pair[0]==ap.server && pair[1]==&lab_ap_service_class && sel==lab_ap_identifier_sel &&
             identifier==&ap.service_id && serial==&ap.serial);
    ap.server[0]=pair[1];
    return ap.server;
}
static void ap_step(void *window,unsigned step) {
    EV_CHECK(window==ap.window && step==ap.window_steps);
    ap.window_steps++;
}
void lab_ap_hidden(void *obj,void *cmd,unsigned value) { ap_step(obj,0); EV_CHECK(!value); }
void *lab_ap_layer(void *obj) { ap_step(obj,1); return &ap.layer; }
void lab_ap_mask(void *layer,void *cmd,unsigned mask) { EV_CHECK(layer==&ap.layer && mask==2); }
void lab_ap_opaque(void *obj,void *cmd,unsigned value) { ap_step(obj,2); EV_CHECK(!value); }
void *lab_ap_clear(void *cls) { EV_CHECK(cls==lab_ap_colors); return &ap.clear; }
void lab_ap_color(void *obj,void *cmd,void *value) { ap_step(obj,3); EV_CHECK(value==&ap.clear); }
void lab_ap_level(void *obj,void *cmd,double value) { ap_step(obj,4); EV_CHECK(value==1115.0); }
void lab_ap_controls(void *obj,void *cmd,unsigned value) { ap_step(obj,5); EV_CHECK(!value); }
void lab_ap_root(void *obj,void *cmd,void *root) { ap_step(obj,6); EV_CHECK(root==&ap.root); }
void lab_ap_delegate(void *obj,void *cmd,void *window) { ap_step(window,7); EV_CHECK(obj==&ap.orientation); }
void lab_ap_begin(void *obj) { EV_CHECK(obj==&ap.orientation); }
void *lab_ap_attributes(void *base,unsigned qos,int relative) {
    EV_CHECK(!base && qos==33 && !relative);
    return &ap.attributes;
}
void *lab_ap_queue(const char *name,void *attrs) {
    EV_CHECK(name==lab_ap_queue_name && attrs==&ap.attributes);
    return &ap.queue;
}
void lab_ap_watch(void *queue,STBlock *block) {
    EV_CHECK(queue==&ap.queue && block->owner==ap.window && block->invoke==lab_ap_watch_task);
    ap_copy_block(&ap.watch,block);
}
void *lab_ap_purple(void *cls) { EV_CHECK(cls==lab_ap_colors); return &ap.purple; }
void lab_ap_debug(void *obj,void *color,double width) {
    ap_step(obj,8);
    EV_CHECK(color==&ap.purple && width==10.0);
}
void *lab_ap_window_scene(void *obj) { ap_step(obj,9); return 0; }
void lab_ap_detach(void *obj,void *cmd,void *window) { ap_step(window,10); EV_CHECK(!obj); }
void lab_ap_interaction(void *window,void *cmd,unsigned value) { ap_step(window,11); EV_CHECK(!value); }

// The monitor and timeout closures must share one forwarded byref cell.
void *lab_ap_group(void) { return &ap.group; }
void lab_ap_enter(void *group) { EV_CHECK(group==&ap.group && !ap.entered); ap.entered++; }
void *lab_ap_monitor_config(void *cls) { EV_CHECK(cls==&lab_ap_config_class); return &ap.config; }
STBlock *lab_ap_block(APRelease *block) {
    EV_CHECK(block->base.invoke==lab_ap_release && block->base.owner==&ap.object && block->group==&ap.group);
    APFlag *flag=block->flag;
    EV_CHECK(flag->forward==flag && flag->flags==lab_ap_byref && !flag->done);
    ap.flag=*flag;
    flag->forward=ap.flag.forward=&ap.flag;
    ap_copy_block(&ap.release.base,&block->base);
    ap.release.group=block->group;
    ap.release.flag=&ap.flag;
    return &ap.release.base;
}
void lab_ap_handler(void *obj,void *cmd,STBlock *block) {
    EV_CHECK(obj==&ap.config && block->owner==&ap.release && block->invoke==(void (*)(STBlock *,void *))lab_ap_layout);
    ap_copy_block(&ap.layout_block,block);
}
void *lab_ap_monitor(void *cls,void *cmd,void *config) {
    EV_CHECK(cls==&lab_ap_monitor_class && config==&ap.config && ap.layout_block.owner);
    return &ap.monitor;
}
uintptr_t lab_ap_delay(uintptr_t start,uintptr_t delta) {
    EV_CHECK(!start && delta==500000000);
    return delta;
}
void *lab_ap_background(unsigned qos,unsigned flags) {
    EV_CHECK(qos==17 && !flags);
    return &ap.background;
}
void lab_ap_schedule(uintptr_t delay,void *queue,STBlock *block) {
    EV_CHECK(delay==500000000 && queue==&ap.background && block->owner==&ap.release && block->invoke==lab_ap_timeout);
    ap_copy_block(&ap.timeout,block);
    ap.scheduled++;
}
void lab_ap_dispose(APFlag *cell,unsigned mode) { EV_CHECK(cell->forward==&ap.flag && mode==8); }
void lab_ap_lock(void *obj) {
    EV_CHECK(obj==&ap.object && !ap.locked);
    ap.locked=1;
    ap.attempts++;
}
void lab_ap_unlock(void *obj) { EV_CHECK(obj==&ap.object && ap.locked); ap.locked=0; }
void lab_ap_leave(void *group) {
    EV_CHECK(group==&ap.group && ap.locked && !ap.left && ap.flag.done && ap.attempts==1);
    ap.left++;
}
void *lab_ap_get_layout(void *monitor) { EV_CHECK(monitor==&ap.monitor); return &ap.layout; }
DPList *lab_ap_elements(void *obj) { EV_CHECK(obj==&ap.layout); return &ap.elements; }
STRecord *lab_ap_first(DPList *list) {
    EV_CHECK(list==&ap.elements);
    return list->count?list->items[0]:0;
}
STRecord *lab_ap_at(DPList *list,void *cmd,uintptr_t index) {
    EV_CHECK(!index && list->count==1);
    return lab_ap_first(list);
}
const char *lab_ap_id(STRecord *obj) { EV_CHECK(!obj || obj==&st.records[1]); return obj?obj->identifier:0; }
void *lab_ap_format(void *cls,void *cmd,const char *format,...) {
    __builtin_va_list args;
    __builtin_va_start(args,format);
    uintptr_t count=__builtin_va_arg(args,uintptr_t);
    const char *identifier=__builtin_va_arg(args,const char *);
    __builtin_va_end(args);
    EV_CHECK(cls==&lab_ap_string_class && format==lab_ap_format_string && count==ap.elements.count);
    EV_CHECK(identifier==(count?st.records[1].identifier:lab_ap_missing));
    return &ap.message;
}

static int ap_layouts(void) {
    REQUIRE(ev_slot(1680)==ap.cap && ap.cap[1]==ap.snapshot && ap.cap[2]==ap.remote &&
            ap.cap[3]==ap.supplement && ap.cap[4]==ap.server && lab_ap_screens(ap.cap)==ap.window);
    REQUIRE(ap.supplement[1]==&ap.endpoint && ap.remote[1]==&ap.endpoint && ap.disabled==3);
    REQUIRE(ap.window_steps==12 && ap.window[117]==&ap.root && ap.window[116]==&ap.orientation &&
            ap.window[119]==&ap.queue && !ap.window[121] && ap.watch.owner==ap.window);
    REQUIRE(lab_ap_service_get(ap.server)==ap.cap && lab_ap_screen_get(ap.window)==ap.cap);
    lab_ap_capture_set(ap.cap,0,lab_ev_app);
    REQUIRE(lab_ap_capture_get(ap.cap)==lab_ev_app);
    lab_ap_capture_set(ap.cap,0,0);
    REQUIRE(!lab_ap_capture_get(ap.cap) && ap.cap[9]==&ap.monitor && ap.cap[10]==&ap.group);
    REQUIRE(ap.entered==1 && ap.scheduled==1 && !ap.attempts && !ap.flag.done);
    for(unsigned i=0;i<2;i++) {
        if((ca.pass+i)&1) ap.timeout.invoke(&ap.timeout,0);
        else {
            typedef void (*Layout)(STBlock *,void *,void *);
            Layout invoke=(Layout)ap.layout_block.invoke;
            invoke(&ap.layout_block,&ap.monitor,&ap.layout);
        }
        REQUIRE(!bad && ap.attempts==i+1 && ap.flag.done && !ap.locked && ap.left==1);
    }
    REQUIRE(lab_ap_bundle(ap.cap)==(ap.elements.count==1?st.records[1].identifier:0));
    return !bad;
}
void *lab_ap_manager(void *cls) {
    EV_CHECK(cls==&lab_ap_user_class && lab_manager);
    return lab_manager;
}
void lab_ap_stakeholder(void *manager,void *cmd,void *obj) {
    EV_CHECK(manager==lab_manager && obj==ap.session && !ap.stakeholder);
    ap.stakeholder=obj;
}
unsigned lab_ap_is_multi(void *manager) { EV_CHECK(manager==lab_manager); return lab_multi; }
unsigned lab_ap_is_login(void *manager) { EV_CHECK(manager==lab_manager); return 0; }
void *lab_ap_current_user(void *manager) {
    EV_CHECK(manager==lab_manager && lab_multi && !ap.reads);
    ap.reads++;
    return &ap.user;
}
unsigned lab_ap_user_type(void *obj) { EV_CHECK(obj==&ap.user); return lab_ephemeral; }
void lab_ap_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned offsets[]={360,356,352,348,416};
    EV_CHECK(ap.traces<5 && code==0x2b845118-offsets[ap.traces] && !(a|b|c|d));
    ap.traces++;
}

// Bind three distinct receive rights in this guest task only. No host registration.
void lab_ap_run_once(uintptr_t *cell,void *body) {
    EV_CHECK(cell==&lab_ap_once_cell && !*cell && body==&lab_ap_once_body);
    lab_ap_ports();
    *cell=UINTPTR_MAX;
}
unsigned lab_ap_receive_right(unsigned bootstrap,const char *name,Port *port,unsigned flags) {
    unsigned i=ap.rights;
    EV_CHECK(bootstrap==ap.bootstrap && i<3 && !flags && !*port);
    EV_CHECK(name==(i==0?lab_ap_port0:i==1?lab_ap_port1:lab_ap_port2));
    if(bad) return 1;
    Port p=allocate_port();
    EV_CHECK(p && p!=UINT32_MAX);
    *port=ap.ports[ap.rights++]=p;
    return 0;
}
void lab_ap_copy_empty(void **dst,void *value) {
    EV_CHECK(!value && !*dst);
    ap.copied++;
}
static int ap_finish(void) {
    REQUIRE(!bad && ap.traces==5 && ap.weak_releases==5 && ev_slot(680)==ap.session && ap.stakeholder==ap.session);
    REQUIRE(ap.session[1]==lab_manager && ap.session[2]==rs.manager && ap.session[3]==st.app);
    REQUIRE(lab_ap_multi(ap.session)==(ca.pass>=3) && !lab_ap_login(ap.session));
    unsigned type=ca.pass<3?0:ca.pass-2;
    REQUIRE(lab_ap_type(ap.session)==type && lab_ap_type(ap.session)==type && ap.reads==(ca.pass>=3));
    REQUIRE(lab_ap_once_cell==UINTPTR_MAX && ap.rights==3);
    lab_ap_checkin(&lab_ap_legacy_class);
    REQUIRE(ap.rights==3 && ap.copied==6);
    for(unsigned i=0;i<3;i++) {
        APBinding *item=ap.bindings[i];
        REQUIRE(item->port==ap.ports[i] && item->handler==(i==2?lab_ap_handler2:lab_ap_handler0));
        REQUIRE(item->size==(i==2?2096:2112) && item->table==(i==2?&lab_ap_table2:&lab_ap_table0));
        for(unsigned j=0;j<i;j++) REQUIRE(item->port!=ap.ports[j]);
        REQUIRE(!drop_receive(item->port));
    }
    REQUIRE(ap_events());
    REQUIRE(ap_layouts());
    return !bad;
}
static void ap_report(void) {
    say("LIBKERNEL SB appearance 4 subscriptions, 4 timestamp updates, 2 completions, 2 cancellations\n");
    say("LIBKERNEL SB capture 4 windows, 4 service delegates, 2 layouts first, 2 timeouts first, 4 group leaves\n");
    say("LIBKERNEL SB layout 2 primary IDs, 1 empty, 1 multiple, 4 later callbacks ignored\n");
    say("LIBKERNEL SB sessions 4 stakeholders, 2 single, 1 regular multi, 1 ephemeral multi\n");
    say("LIBKERNEL SB legacy 4 cold and 4 warm checks, 12 local receive rights released\n");
}
