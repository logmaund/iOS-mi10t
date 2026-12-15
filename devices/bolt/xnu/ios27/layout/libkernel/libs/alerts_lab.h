// Alert objects and collection storage are scoped to a single launch pass.
typedef struct { void *data[4]; unsigned count; } MASet;
#ifdef __arm64e__
#define MA_CLASS __ptrauth(2,1,27361)
#define MA_INVOKE __ptrauth(0,1,0)
#else
#define MA_CLASS
#define MA_INVOKE
#endif
typedef struct MATransition {
    void * MA_CLASS isa;
    uintptr_t flags;
    void (* MA_INVOKE invoke)(struct MATransition *,void *,void *,void *);
    void *descriptor,*owner;
} MATransition;
typedef struct MAWork {
    void * MA_CLASS isa;
    uintptr_t flags;
    void (* MA_INVOKE invoke)(struct MAWork *);
    void *descriptor,*owner;
} MAWork;
#undef MA_CLASS
#undef MA_INVOKE
_Static_assert(sizeof(MATransition)==40 && sizeof(MAWork)==40,"Alert blocks");
extern void lab_ma_transition(MATransition *,void *,void *,void *),lab_ma_deliver(MAWork *);
extern void lab_ma_schedule(unsigned sequence);
extern void *lab_ma_queue(void *),*lab_ma_presenter(void *),*lab_ma_get_system(void *),*lab_ma_delegate(void *);
extern void lab_ma_hold(void *,void *,unsigned,const void *),lab_ma_append(void *,void *,void *);
extern void lab_ma_prepend(void *,void *,void *),lab_ma_remove(void *,void *,void *);
extern unsigned lab_ma_contains(void *,void *,void *),lab_ma_has(void *);
extern unsigned lab_ma_showing(void *),lab_ma_allowed(void *),lab_ma_foreground(void *);
extern MASet *lab_ma_drain(void *);
extern uintptr_t lab_send_local(void *);
char lab_ma_modal_class,lab_ma_pres_class,lab_ma_items_class,lab_ma_queue_class,
     lab_ma_order_class,lab_ma_set_class,lab_ma_center_class,lab_ma_config_class,
     lab_ma_monitor_class,lab_ma_hash_class,lab_ma_lane,lab_ma_descriptor;
void *lab_ma_order_cell,*lab_ma_set_cell,*lab_ma_queue_cell;
const int lab_ma_modal_offset=784,lab_ma_pres_offset=776,lab_ma_items_offset=2136;
const char lab_ma_modal_name[]="SpringBoard - SBModalAlertPresentationCoordinator",
    lab_ma_items_name[]="SpringBoard - SBAlertItemsController",lab_ma_startup[]="StartupTransition",
    lab_ma_buddy_sel[]="_buddyDidExit",lab_ma_call_sel[]="_activeCallStateDidChange:",
    lab_ma_button_sel[]="_silencingHardwareButtonPressed:";
const char *lab_ma_note0,**lab_ma_cell1,**lab_ma_cell2,**lab_ma_cell3,**lab_ma_cell4;
static struct {
    void *modal[9],*presenter[6],*items[23],*queue[2][2],*pool;
    const char *names[5];
    MASet sets[5],orders[4],hash,snapshot;
    MATransition transition;
    MAWork pending;
    char config,monitor,layout,context,center,record[2],sample[4],second;
    unsigned traces,sets_used,orders_used,queues,records,weak,copies,destroyed,registrations;
    unsigned releases,runs,requests,expired,installed,armed;
} ma;
static void ma_prepare(void) {
    memset(&ma,0,sizeof(ma));
    lab_ma_queue_cell=&lab_ma_queue_class;
    lab_ma_order_cell=&lab_ma_order_class;
    lab_ma_set_cell=&lab_ma_set_class;
    ma.names[0]=lab_ma_note0="SBSetupBuddyCompletedNotification";
    ma.names[1]="SBActiveCallStateChangedNotification";
    ma.names[2]="SBLockButtonPressedNotification";
    ma.names[3]="SBActionButtonPressedNotification";
    ma.names[4]="SBVolumeButtonPressedNotification";
    lab_ma_cell1=ma.names+1;
    lab_ma_cell2=ma.names+2;
    lab_ma_cell3=ma.names+3;
    lab_ma_cell4=ma.names+4;
    EV_CHECK(!ev_slot(784) && !ev_slot(776) && !ev_slot(2136));
}
void *lab_ma_alloc(void *cls) {
    if(cls==&lab_ma_modal_class) return ma.modal;
    if(cls==&lab_ma_pres_class) return ma.presenter;
    EV_CHECK(cls==&lab_ma_items_class);
    return ma.items;
}
void *lab_ma_super(void **args,const char *sel) {
    void *obj=args[0],*cls=args[1];
    EV_CHECK(sel==lab_kit_init_sel && ((obj==ma.modal && cls==&lab_ma_modal_class) ||
        (obj==ma.presenter && cls==&lab_ma_pres_class) || (obj==ma.items && cls==&lab_ma_items_class) ||
        ((obj==ma.queue[0] || obj==ma.queue[1]) && cls==&lab_ma_queue_class)));
    return obj;
}
void *lab_ma_set(void *cls) {
    EV_CHECK(cls==&lab_ma_set_class && ma.sets_used<5);
    return ma.sets+ma.sets_used++%5;
}
void *lab_ma_order(void *cls) {
    EV_CHECK(cls==&lab_ma_order_class && ma.orders_used<4);
    return ma.orders+ma.orders_used++%4;
}
void *lab_ma_new_queue(void *cls) {
    EV_CHECK(cls==&lab_ma_queue_class && ma.queues<2);
    return lab_ma_queue(ma.queue[ma.queues++%2]);
}
void *lab_ma_hash(void *cls) { EV_CHECK(cls==&lab_ma_hash_class); return &ma.hash; }
void lab_ma_nil(void **dst,void *value) {
    EV_CHECK((dst==ma.presenter+1 || dst==ma.presenter+2) && !value && !*dst);
}
void lab_ma_no_scene(void *scene,void *cmd,void *owner) { EV_CHECK(!scene && owner==ma.presenter); }
void *lab_ma_weak(void **slot,void *obj) {
    if(slot==ma.modal+1) EV_CHECK(obj==lab_ev_app);
    else { EV_CHECK(obj==ma.modal || obj==ma.items); ma.weak++; }
    return *slot=obj;
}
void lab_ma_copy(void **dst,void **src) {
    EV_CHECK(*src==ma.modal || *src==ma.items);
    *dst=*src;
    ma.copies++;
}
void lab_ma_destroy(void **slot) {
    EV_CHECK(*slot==ma.modal || *slot==ma.items);
    *slot=NULL;
    ma.destroyed++;
}
void lab_ma_diagnostic(GPBlock *block,void *arg) { EV_CHECK(false); }
void *lab_ma_record(void *lane,const char *name,GPBlock *block) {
    EV_CHECK(lane==&lab_ma_lane && ma.records<2 && block->isa==lab_ev_stack &&
             block->flags==lab_ev_block_flags && block->descriptor==&lab_ma_descriptor &&
             block->invoke==lab_ma_diagnostic && block->owner==(ma.records?ma.items:ma.modal) &&
             name==(ma.records?lab_ma_items_name:lab_ma_modal_name));
    return ma.record+ma.records++%2;
}
void *lab_ma_center(void *cls) { EV_CHECK(cls==&lab_ma_center_class); return &ma.center; }
void lab_ma_observe(void *center,void *cmd,void *obj,const char *sel,const char *name,void *filter) {
    unsigned i=ma.registrations++;
    EV_CHECK(center==&ma.center && obj==ma.items && !filter && i<5 && name==ma.names[i] &&
             sel==(i==0?lab_ma_buddy_sel:i==1?lab_ma_call_sel:lab_ma_button_sel));
}
Counter *lab_ma_local(void *cls) {
    EV_CHECK(!ma.pool && cls==lab_defaults_class);
    ma.pool=objc_autoreleasePoolPush();
    return (Counter *)lab_send_local(cls);
}
unsigned lab_ma_suppress(void *obj) {
    void *installed=NULL;
    memcpy(&installed,(char *)lab_local_object+176,sizeof(installed));
    EV_CHECK(obj && ma.pool && obj==installed);
    return !(ca.pass&1);
}
void lab_ma_end_local(void) {
    objc_release(lab_local_object);
    objc_autoreleasePoolPop(ma.pool);
    ma.pool=NULL;
}
void lab_ma_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned codes[]={0x2b845024,0x2b845028,0x2b84502c,0x2b845108,0x2b84510c,0x2b8450e0};
    EV_CHECK(ma.traces<6 && code==codes[ma.traces] && !(a|b|c|d));
    ma.traces++;
}

unsigned lab_ma_count(MASet *s) { return s->count; }
unsigned lab_ma_contains_item(MASet *s,void *cmd,void *obj) {
    for(unsigned i=0;i<s->count;i++) if(s->data[i]==obj) return 1;
    return 0;
}
void lab_ma_insert(MASet *s,void *cmd,void *obj,unsigned at) {
    if(lab_ma_contains_item(s,NULL,obj)) return;
    EV_CHECK(obj && at<=s->count && s->count<4);
    if(bad) return;
    for(unsigned i=s->count;i>at;i--) s->data[i]=s->data[i-1];
    s->data[at]=obj;
    s->count++;
}
void lab_ma_add(MASet *s,void *cmd,void *obj) { lab_ma_insert(s,NULL,obj,s->count); }
void lab_ma_erase(MASet *s,void *cmd,void *obj) {
    for(unsigned i=0;i<s->count;i++) if(s->data[i]==obj) {
        for(;i+1<s->count;i++) s->data[i]=s->data[i+1];
        s->data[--s->count]=NULL;
        return;
    }
}
MASet *lab_ma_snapshot(MASet *s) { ma.snapshot=*s; return &ma.snapshot; }
void lab_ma_clear(MASet *s) { memset(s,0,sizeof(*s)); }
MASet *lab_ma_array(MASet *s) { EV_CHECK(s==&ma.snapshot); return s; }
void *lab_ma_config(void *cls) { EV_CHECK(cls==&lab_ma_config_class); return &ma.config; }
void lab_ma_install(void *config,void *cmd,MATransition *b) {
    EV_CHECK(config==&ma.config && !ma.installed && b->isa==lab_ev_stack &&
        b->flags==lab_ev_block_flags && b->descriptor==&lab_ma_descriptor &&
        b->invoke==lab_ma_transition && b->owner==ma.items);
    ma.transition.invoke=b->invoke;
    ma.transition.owner=b->owner;
    ma.installed++;
}
void *lab_ma_monitor(void *cls,void *cmd,void *config) {
    EV_CHECK(cls==&lab_ma_monitor_class && config==&ma.config && ma.installed==1);
    return &ma.monitor;
}
void lab_ma_enqueue(MAWork *b) {
    EV_CHECK(!lab_lang_pending() && !ma.armed && b->isa==lab_ev_stack &&
        b->flags==lab_ev_block_flags && b->descriptor==&lab_ma_descriptor &&
        b->invoke==lab_ma_deliver && b->owner==ma.items);
    ma.pending.invoke=b->invoke;
    ma.pending.owner=b->owner;
    ma.armed=1;
    lab_ma_schedule(ma.runs);
}
void lab_ma_run(unsigned sequence) {
    EV_CHECK(sequence==ma.runs && lab_lang_running() && ma.armed && ma.pending.invoke==lab_ma_deliver);
    ma.pending.invoke(&ma.pending);
    ma.pending.owner=NULL;
    ma.armed=0;
    ma.runs++;
}
void lab_ma_check_lane(void) { EV_CHECK(!lab_lang_pending() && !ma.armed); }
void lab_ma_process(void *owner,void *cmd,unsigned animated) {
    EV_CHECK(animated==1);
    if(!owner) {
        EV_CHECK(ma.armed && lab_lang_running() && !ma.pending.owner);
        ma.expired++;
    } else if(ma.armed) {
        EV_CHECK(owner==ma.items && lab_lang_running());
        ma.requests++;
    } else {
        EV_CHECK(owner==ma.items && !ma.sets[3].count);
        ma.releases++;
    }
}
static int ma_queues(void) {
    void *first=ma.items[4],*second=ma.items[5];
    REQUIRE(first==ma.queue[0] && second==ma.queue[1]);
    REQUIRE(!lab_ma_has(first) && !lab_ma_has(second));
    lab_ma_append(first,NULL,ma.sample+1);
    lab_ma_append(first,NULL,ma.sample+2);
    lab_ma_append(first,NULL,ma.sample+1);
    lab_ma_prepend(first,NULL,ma.sample);
    lab_ma_append(second,NULL,ma.sample+3);
    REQUIRE(lab_ma_has(first) && lab_ma_has(second) && ma.orders[0].count==3);
    REQUIRE(lab_ma_contains(first,NULL,ma.sample+1) && !lab_ma_contains(first,NULL,ma.sample+3));
    lab_ma_remove(first,NULL,ma.sample+1);
    MASet *out=lab_ma_drain(first);
    REQUIRE(out==&ma.snapshot && out->count==2 && out->data[0]==ma.sample && out->data[1]==ma.sample+2);
    REQUIRE(!lab_ma_has(first) && lab_ma_has(second));
    out=lab_ma_drain(second);
    REQUIRE(out->count==1 && out->data[0]==ma.sample+3 && !lab_ma_has(second));
    REQUIRE(!lab_ma_drain(first)->count);
    return !bad;
}
static int ma_holds(void) {
    MASet *s=ma.items[10];
    REQUIRE(s==ma.sets+3 && s->count==1 && s->data[0]==lab_ma_startup);
    lab_ma_hold(ma.items,NULL,1,lab_ma_startup);
    REQUIRE(s->count==1);
    lab_ma_hold(ma.items,NULL,1,&ma.second);
    REQUIRE(s->count==2);
    lab_ma_hold(ma.items,NULL,0,lab_ma_startup);
    REQUIRE(!ma.releases && s->count==1 && s->data[0]==&ma.second);
    lab_ma_hold(ma.items,NULL,0,&ma.second);
    REQUIRE(ma.releases==1 && !s->count);
    lab_ma_hold(ma.items,NULL,0,&ma.second);
    REQUIRE(ma.releases==1);
    return !bad;
}
static int ma_layout(void) {
    REQUIRE(ma.installed==1 && ma.items[17]==&ma.monitor && !lab_lang_pending());
    for(unsigned expired=0;expired<2;expired++) {
        ma.transition.invoke(&ma.transition,&ma.monitor,&ma.layout,&ma.context);
        REQUIRE(ma.armed && lab_lang_pending() && ma.requests==expired && !ma.expired);
        if(expired) ma.pending.owner=NULL;
        lab_lang_pump();
        REQUIRE(!lab_lang_pending() && !ma.armed && ma.requests==1 && ma.expired==expired);
    }
    return ma.runs==2 && !bad;
}

static int ma_finish(void) {
    REQUIRE(!bad && ma.traces==6 && !ma.pool && ma.records==2 && ma.registrations==5);
    REQUIRE(ma.queues==2 && ma.orders_used==4 && ma.sets_used==5);
    REQUIRE(ev_slot(784)==ma.modal && ev_slot(776)==ma.presenter && ev_slot(2136)==ma.items);
    REQUIRE(ma.modal[2]==rs.scene[11] && ma.modal[2]==&rs.deactivate && ma.modal[8]==ma.record);
    REQUIRE(ma.items[1]==ap.session && ma.items[2]==rs.manager && ma.items[3]==st.app);
    REQUIRE(ma.items[14]==ma.record+1 && ((unsigned char *)ma.items)[108]==!(ca.pass&1));
    REQUIRE(lab_ma_delegate(ma.modal)==lab_ev_app && lab_ma_presenter(ma.modal)==ma.presenter);
    REQUIRE(lab_ma_get_system(ma.items)==ma.presenter && lab_ma_foreground(ma.presenter));
    REQUIRE(!lab_ma_showing(ma.modal) && lab_ma_allowed(ma.modal));
    lab_ma_add(&ma.hash,NULL,ma.sample);
    REQUIRE(lab_ma_showing(ma.modal) && !lab_ma_allowed(ma.modal));
    lab_ma_erase(&ma.hash,NULL,ma.sample);
    REQUIRE(!lab_ma_showing(ma.modal) && lab_ma_allowed(ma.modal));
    REQUIRE(ma_holds() && ma_queues() && ma_layout());
    REQUIRE(ma.weak==2 && ma.copies==5 && ma.destroyed==7);
    ma.modal[1]=NULL;
    REQUIRE(!lab_ma_delegate(ma.modal));
    ev_assign(784,NULL);
    ev_assign(776,NULL);
    ev_assign(2136,NULL);
    return !bad;
}
static void ma_report(void) {
    say("LIBKERNEL SB modal 4 system presenters, 4 deactivation links, 4 delegate round trips\n");
    say("LIBKERNEL SB alerts 8 queues, 20 notification registrations, 2 suppression flags set\n");
    say("LIBKERNEL SB alert hold 4 startup reasons, 4 duplicate holds, 4 final releases\n");
    say("LIBKERNEL SB alert queues 4 ordered drains, 4 independent second queues, 4 empty drains\n");
    say("LIBKERNEL SB alert layout 8 copied transitions, 4 main queue deliveries, 4 expired owners ignored\n");
}
