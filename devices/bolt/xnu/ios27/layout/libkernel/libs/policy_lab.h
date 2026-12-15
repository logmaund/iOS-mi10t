// Only construction, dependency wiring and registration. The keybag is the
// existing guest object. No credentials, storage, device services or IPC.
extern void *lab_gp_bag(void *), *lab_gp_session(void *), *lab_gp_restart(void *);
extern void *lab_gp_get_update(void *), *lab_gp_get_cloud(void *), *lab_gp_get_handler(void *);
extern void *lab_gp_assertions(void *), *lab_gp_display(void *);
extern void lab_gp_model(void *,void *,void *);
char lab_gp_policy_class,lab_gp_edu_class,lab_gp_auth_class,lab_gp_assert_class,lab_gp_lock_class,
     lab_gp_handler_class,lab_gp_update_class,lab_gp_cloud_class,lab_gp_journal_class,
     lab_gp_prevent_class,lab_gp_transient_class,lab_gp_display_class,lab_gp_service_class,
     lab_gp_date_class,lab_gp_map_class,lab_gp_set_class,lab_gp_center_class,lab_gp_compound_class,
     lab_gp_queue,lab_gp_descriptor;
const int lab_gp_auth_offset=696,lab_gp_lock_offset=688,lab_gp_handler_offset=1496,
          lab_gp_update_offset=1720,lab_gp_cloud_offset=1704;
const char lab_gp_feature_name[]="HasSEP",lab_gp_deferral_name[]="secureDisplayDeferral",
    lab_gp_sync_name[]="kSBSyncSessionBegan",lab_gp_setup_name[]="SBSetupBuddyCompletedNotification",
    lab_gp_diagnostic_name[]="SpringBoard - SBFAuthenticationAssertionManager",
    lab_gp_capability0[]="cachePasscode:",lab_gp_capability1[]="clearPasscodeCache",
    lab_gp_setup_sel[]="_uncachePasscodeIfNecessary",lab_gp_update_sel[]="_authRequestCompleted:",
    lab_gp_update_name[]="SBFUserAuthenticationRequestCompletedNotification";
const char **lab_gp_note_cell;

static struct {
    void *policy[7],*auth[17],*edu[4],*journal[10],*assertions[4],*lock[7],*display[5],*update[5],*cloud[4];
    char handler[9],prevent,transient,service,set,deferral,record,center,extended,date,maps[2];
    const char *note;
    void *bag_observer,*thermal_observer,*private_observer,*model_delegate,*service_delegate;
    void **handler_slot;
    unsigned constructors,features,refreshes,models,notes,timers,registrations,requests,probes;
    unsigned weak_created,weak_copied,weak_destroyed,blocks,traces,map_count;
} gp;

static void gp_prepare(void) {
    memset(&gp,0,sizeof(gp));
    gp.note=lab_gp_update_name;
    lab_gp_note_cell=&gp.note;
    EV_CHECK(!ev_slot(696) && !ev_slot(688) && !ev_slot(1496) && !ev_slot(1720) && !ev_slot(1704));
}
void *lab_gp_alloc(void *cls) {
    if(cls==&lab_gp_policy_class) return gp.policy;
    if(cls==&lab_gp_edu_class) return gp.edu;
    if(cls==&lab_gp_auth_class) return gp.auth;
    if(cls==&lab_gp_lock_class) return gp.lock;
    if(cls==&lab_gp_update_class) return gp.update;
    EV_CHECK(cls==&lab_gp_cloud_class);
    return gp.cloud;
}
void *lab_gp_new(void *cls) {
    if(cls==&lab_gp_assert_class) return lab_gp_assertions(gp.assertions);
    if(cls==&lab_gp_display_class) return lab_gp_display(gp.display);
    if(cls==&lab_gp_journal_class) return gp.journal;
    if(cls==&lab_gp_prevent_class) return &gp.prevent;
    if(cls==&lab_gp_transient_class) return &gp.transient;
    if(cls==&lab_gp_set_class) return &gp.set;
    if(cls==&lab_gp_service_class) return &gp.service;
    EV_CHECK(cls==&lab_gp_handler_class);
    return gp.handler;
}
void *lab_gp_super(void **args,const char *sel) {
    void *obj=args[0],*cls=args[1];
    EV_CHECK(sel==lab_kit_init_sel && ((obj==gp.policy && cls==&lab_gp_policy_class) ||
        (obj==gp.edu && cls==&lab_gp_edu_class) || (obj==gp.auth && cls==&lab_gp_auth_class) ||
        (obj==gp.assertions && cls==&lab_gp_assert_class) || (obj==gp.display && cls==&lab_gp_display_class) ||
        (obj==gp.lock && cls==&lab_gp_lock_class) || (obj==gp.update && cls==&lab_gp_update_class) ||
        (obj==gp.cloud && cls==&lab_gp_cloud_class)));
    gp.constructors++;
    return obj;
}
static void *gp_model_value(void) { return ca.pass==4?gp.edu:gp.journal; }
unsigned lab_gp_feature(const char *name) {
    // This QEMU device has no secure enclave. The fallback is an empty model.
    EV_CHECK(name==lab_gp_feature_name && ca.pass!=4 && !gp.features);
    gp.features++;
    return 0;
}
void lab_gp_refresh(void *model,void *cmd,unsigned notify) {
    EV_CHECK(ca.pass==4 && model==gp.edu && gp.edu[1]==providers.bag && notify==1);
    gp.refreshes++;
}
void lab_gp_delegate(void *obj,void *cmd,void *delegate) {
    if(obj==&gp.service) {
        EV_CHECK(delegate==gp.display && !gp.service_delegate);
        gp.service_delegate=delegate;
    } else {
        EV_CHECK(obj==gp_model_value() && delegate==gp.auth && !gp.model_delegate);
        gp.model_delegate=delegate;
        gp.models++;
    }
}
void lab_gp_bag_observer(void *obj,void *cmd,void *owner) {
    EV_CHECK(obj==providers.bag && owner==gp.auth && !gp.bag_observer);
    gp.bag_observer=owner;
}
void *lab_gp_state(void *obj) { EV_CHECK(obj==providers.bag); return &gp.extended; }
unsigned lab_gp_state_code(void *obj) { EV_CHECK(obj==&gp.extended); return ca.pass&1?1:2; }
unsigned lab_gp_configured(void *obj) { EV_CHECK(obj==providers.bag); return 1; }
unsigned lab_gp_locked(void *obj) { EV_CHECK(obj==&gp.extended); return 1; }
void *lab_gp_date(void *cls) { EV_CHECK(cls==&lab_gp_date_class); return &gp.date; }
void lab_gp_request(void *obj,void *cmd,unsigned mode,unsigned post) {
    EV_CHECK(obj==gp.display && mode==1 && !post);
    gp.requests++;
}
void lab_gp_timer(void *obj) { EV_CHECK(obj==gp.auth && gp.registrations==2); gp.timers++; }

// These stack blocks sign the class pointer with PACDA using the field
// address and discriminator 0x6ae1. Authenticate on load before comparison.
typedef struct GPBlock {
#ifdef __arm64e__
    void * __ptrauth(2,1,27361) isa;
#else
    void *isa;
#endif
    uintptr_t flags;
#ifdef __arm64e__
    void (* __ptrauth(0,1,0) invoke)(struct GPBlock *,void *);
#else
    void (*invoke)(struct GPBlock *,void *);
#endif
    void *descriptor,*owner;
} GPBlock;
_Static_assert(sizeof(GPBlock)==40 && offsetof(GPBlock,owner)==32,"Policy block layout");

// The three callbacks are registration-only endpoints. Catch unexpected delivery.
void lab_gp_diagnostic(GPBlock *b,void *arg) { EV_CHECK(false); }
void lab_gp_notification(GPBlock *b,void *arg) { EV_CHECK(false); }
void lab_gp_changed(GPBlock *b,void *arg) { EV_CHECK(false); }
void *lab_gp_weak(void **slot,void *owner) {
    if(slot==gp.display+4) {
        EV_CHECK(owner==gp.handler && !gp.handler_slot);
        gp.handler_slot=slot;
    } else {
        EV_CHECK(owner==gp.assertions || owner==gp.auth);
        gp.weak_created++;
    }
    return *slot=owner;
}
void lab_gp_copy(void **slot,void **src) {
    EV_CHECK(*src==gp.assertions || *src==gp.auth);
    *slot=*src;
    gp.weak_copied++;
}
void lab_gp_destroy(void **slot) {
    EV_CHECK(*slot==gp.auth || *slot==gp.assertions);
    *slot=NULL;
    gp.weak_destroyed++;
}
static void gp_capture(GPBlock *block,unsigned i) {
    EV_CHECK(block && gp.blocks==i);
    EV_CHECK(block->isa==lab_ev_stack);
    EV_CHECK(block->flags==lab_ev_block_flags && block->descriptor==&lab_gp_descriptor);
    EV_CHECK(block->owner==(i?gp.auth:gp.assertions));
    EV_CHECK(block->invoke==(i==0?lab_gp_diagnostic:i==1?lab_gp_notification:lab_gp_changed));
    gp.blocks++;
}
void *lab_gp_record(void *queue,const char *name,GPBlock *block) {
    EV_CHECK(queue==&lab_gp_queue && name==lab_gp_diagnostic_name);
    gp_capture(block,0);
    return &gp.record;
}
void *lab_gp_center(void *cls) { EV_CHECK(cls==&lab_gp_center_class); return &gp.center; }
void *lab_gp_subscribe(void *center,void *cmd,const char *name,void *obj,void *queue,GPBlock *block) {
    EV_CHECK(center==&gp.center && name==lab_gp_sync_name && !obj && !queue && !gp.registrations);
    gp_capture(block,1);
    gp.registrations++;
    return &gp.center;
}
unsigned lab_gp_responds(void *owner,const char *name) {
    // Both selectors are present in the pinned class. Never invoke either method.
    EV_CHECK(owner==gp.policy && name==(gp.probes?lab_gp_capability1:lab_gp_capability0));
    gp.probes++;
    return name==lab_gp_capability0 || name==lab_gp_capability1;
}
void lab_gp_observe(void *center,void *cmd,void *observer,const char *sel,const char *name,void *obj) {
    EV_CHECK(center==&gp.center && !obj);
    EV_CHECK((gp.registrations==1 && observer==gp.auth && sel==lab_gp_setup_sel && name==lab_gp_setup_name) ||
        (gp.registrations==2 && observer==gp.update && sel==lab_gp_update_sel && name==lab_gp_update_name));
    gp.registrations++;
}
void *lab_gp_deferral(void *cls,void *cmd,const char *name,GPBlock *block) {
    EV_CHECK(cls==&lab_gp_compound_class && name==lab_gp_deferral_name);
    gp_capture(block,2);
    return &gp.deferral;
}
void lab_gp_observer(void *obj,void *cmd,void *owner) {
    EV_CHECK(owner==gp.lock);
    if(obj==pf.thermal) {
        EV_CHECK(!gp.thermal_observer && obj==ev_slot(2024));
        gp.thermal_observer=owner;
    } else {
        EV_CHECK(obj==gp.auth && obj==ev_slot(696) && !gp.private_observer);
        gp.private_observer=owner;
    }
}
void lab_gp_note(void *obj,void *cmd,unsigned initial) {
    EV_CHECK(obj==gp.lock && initial==1 && gp.private_observer==obj && gp.thermal_observer==obj);
    gp.notes++;
}
void *lab_gp_map(void *cls) {
    EV_CHECK(cls==&lab_gp_map_class && gp.map_count<2);
    return &gp.maps[gp.map_count++&1];
}
void lab_gp_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned codes[]={0x2b84005c,0x2b8450b8,0x2b8450bc,0x2b8450c0,0x2b8450c4,0x2b845020};
    EV_CHECK(gp.traces<6 && code==codes[gp.traces] && !(a|b|c|d));
    gp.traces++;
}

static int gp_finish(void) {
    REQUIRE(!bad && gp.traces==6 && gp.constructors==7+(ca.pass==4));
    REQUIRE(lab_gp_bag(gp.policy)==providers.bag && lab_gp_session(gp.policy)==ap.session &&
            lab_gp_restart(gp.policy)==rs.manager);
    REQUIRE(gp.features==(ca.pass!=4) && gp.refreshes==(ca.pass==4));
    REQUIRE(ev_slot(696)==gp.auth && gp.auth[1]==providers.bag && gp.bag_observer==gp.auth);
    REQUIRE(gp.auth[4]==gp_model_value() && gp.model_delegate==gp.auth && gp.models==1);
    lab_gp_model(gp.auth,NULL,gp_model_value());
    REQUIRE(gp.models==1 && gp.auth[4]==gp_model_value());
    REQUIRE(gp.auth[7]==gp.assertions && gp.auth[8]==gp.policy && gp.auth[14]==gp.display);
    REQUIRE((uintptr_t)gp.auth[13]==INT64_MAX && gp.auth[6]==&gp.date && gp.auth[16]==&gp.deferral);
    REQUIRE((uintptr_t)gp.auth[5]==(ca.pass&1?2:0) && gp.requests==!(ca.pass&1));
    REQUIRE(gp.assertions[1]==&gp.prevent && gp.assertions[2]==&gp.transient && gp.assertions[3]==&gp.record);
    REQUIRE(gp.probes==2 && gp.registrations==3 && gp.blocks==3 && gp.timers==1);
    REQUIRE(gp.weak_created==3 && gp.weak_copied==3 && gp.weak_destroyed==6);
    REQUIRE(ev_slot(688)==gp.lock && gp.lock[1]==pf.thermal && gp.lock[6]==gp.auth && gp.notes==1);
    REQUIRE(gp.display[1]==&gp.service && gp.display[2]==&gp.set && gp.service_delegate==gp.display);
    REQUIRE(ev_slot(1496)==gp.handler && gp.handler_slot==gp.display+4 &&
            lab_gp_get_handler(gp.display)==gp.handler);
    REQUIRE(ev_slot(1720)==gp.update && lab_gp_get_update(gp.policy)==gp.update && gp.update[3]==providers.bag);
    REQUIRE(ev_slot(1704)==gp.cloud && lab_gp_get_cloud(gp.policy)==gp.cloud && gp.cloud[2]==providers.bag);
    REQUIRE(gp.map_count==2 && gp.update[2]==&gp.maps[0] && gp.cloud[1]==&gp.maps[1]);
    // End the simulated handler lifetime, then re-read the original weak getter.
    *gp.handler_slot=NULL;
    REQUIRE(!lab_gp_get_handler(gp.display));
    ev_assign(1496,NULL);
    ev_assign(1720,NULL);
    ev_assign(1704,NULL);
    ev_assign(688,NULL);
    ev_assign(696,NULL);
    return !bad;
}
static void gp_report(void) {
    say("LIBKERNEL SB policy 4 constructors, 4 session and restart links, 3 journal fixtures, 1 educational\n");
    say("LIBKERNEL SB authentication 4 model delegates, 4 sync blocks, 4 setup registrations, 4 timer requests\n");
    say("LIBKERNEL SB display 4 coordinators, 4 weak handlers cleared, 4 local deferrals\n");
    say("LIBKERNEL SB lockout 4 thermal and 4 private observers, 4 initial notifications\n");
    say("LIBKERNEL SB policy links 4 update and 4 cloud managers, 8 distinct maps, 4 completion registrations\n");
}
