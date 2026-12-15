// Local service endpoints for the pinned status and application-controller paths.
// Captures are consumed synchronously while their original stack frames exist.
typedef struct STRecord {
    const char *identifier;
    unsigned restricted,exception,installed,placeholder;
} STRecord;
typedef struct { STRecord *value; } STCache;
#ifdef __arm64e__
#define ST_INVOKE __ptrauth(0,1,0)
#else
#define ST_INVOKE
#endif
typedef struct STBlock {
    void *isa;
    uintptr_t flags;
    void (* ST_INVOKE invoke)(struct STBlock *,void *);
    void *descriptor,*owner;
} STBlock;
typedef struct STFilter {
    void *isa;
    uintptr_t flags;
    unsigned (* ST_INVOKE invoke)(struct STFilter *,STRecord *);
    void *descriptor,*owner;
} STFilter;
#undef ST_INVOKE
extern void lab_st_handler(STBlock *,void *),lab_st_update(STBlock *,void *),lab_st_monitor(STBlock *,void *);
extern unsigned lab_st_installed(STFilter *,STRecord *),lab_st_placeholder(STFilter *,STRecord *);
extern void *lab_st_resolve(void *,void *,const char *),*lab_st_lookup(void *,void *,const char *);

const int lab_st_off1208=1208;
const int lab_st_off1224=1224;
const int lab_st_off1200=1200;
const int lab_st_off1232=1232;
const int lab_st_off1216=1216;
const int lab_st_off1240=1240;
const int lab_st_off1744=1744;
const int lab_st_off1784=1784;
const int lab_st_off1752=1752;
const int lab_st_off1768=1768;
const int lab_st_off1776=1776;
const int lab_st_off1728=1728;
const int lab_st_off2360=2360;
void *lab_st_resolvers,*lab_st_dicts;
char lab_st_descriptor,lab_st_feature;
char lab_st_resolver_class;
char lab_st_session_class;
char lab_st_location_class;
char lab_st_media_class;
char lab_st_background_class;
char lab_st_items_class;
char lab_st_phone_class;
char lab_st_sensor_class;
char lab_st_radio_class;
char lab_st_device_class;
char lab_st_telephony_class;
char lab_st_app_class;
char lab_st_dict_class;
char lab_st_restriction_class;
char lab_st_set_class;
char lab_st_semaphore_class;
char lab_st_monitor_class;
char lab_st_store_class;
char lab_st_record_class;
char lab_st_config_class;
char lab_st_info_class;
char lab_st_placeholder_class;
char lab_st_login_class;
char lab_st_library_class;
char lab_st_predicate_class;
char lab_st_array_class;

static struct {
    void *resolver[2][6],*session[2][6],*transform[2][2],*app[15],*restriction[14];
    STCache cache[2];
    STRecord records[4];
    STBlock *handler;
    char identity[2],batch[2],registry,background,items,changed,current,log;
    char phone,sensor,radio,device,telephony,dict[2],set,semaphore,monitor,predicate,list;
    char keys,config,library;
    unsigned resolvers,sessions,dicts,registered,updates,destroyed,traces,events;
    unsigned configured,filters,restricted,exceptions,locked,lookups,hits,misses,unknown;
} st;

static void st_prepare(void) {
    memset(&st,0,sizeof(st));
    ca.server[2]=&st.registry;
    lab_st_resolvers=&lab_st_resolver_class;
    lab_st_dicts=&lab_st_dict_class;
    st.records[0].identifier="com.apple.springboard";
    st.records[1].identifier="lab.visible";
    st.records[2].identifier="lab.restricted";
    st.records[3].identifier="lab.exception";
    st.records[2].restricted=st.records[3].restricted=st.records[3].exception=1;
}

void *lab_st_alloc(void *cls) {
    if(cls==lab_st_resolvers && st.resolvers<2) {
        unsigned i=st.resolvers++;
        st.resolver[i][4]=&st.identity[i];
        st.resolver[i][5]=&st.cache[i];
        return st.resolver[i];
    }
    if(cls==&lab_st_session_class && st.sessions<2) return st.session[st.sessions++];
    if(cls==lab_st_dicts && st.dicts<2) return &st.dict[st.dicts++];
    if(cls==&lab_st_location_class) return st.transform[0];
    if(cls==&lab_st_media_class) return st.transform[1];
    if(cls==&lab_st_app_class) return st.app;
    if(cls==&lab_st_restriction_class) return st.restriction;
    if(cls==&lab_st_background_class) return &st.background;
    if(cls==&lab_st_items_class) return &st.items;
    if(cls==&lab_st_phone_class) return &st.phone;
    if(cls==&lab_st_sensor_class) return &st.sensor;
    if(cls==&lab_st_radio_class) return &st.radio;
    if(cls==&lab_st_device_class) return &st.device;
    if(cls==&lab_st_telephony_class) return &st.telephony;
    if(cls==&lab_st_set_class) return &st.set;
    if(cls==&lab_st_semaphore_class) return &st.semaphore;
    if(cls==&lab_st_config_class) return &st.config;
    if(cls==&lab_st_library_class) return &st.library;
    EV_CHECK(0);
    return 0;
}
void *lab_st_super(void **pair,const char *sel) {
    void **obj=pair[0];
    EV_CHECK(sel==lab_kit_init_sel && obj && !obj[0] &&
        (((obj==st.session[0] || obj==st.session[1]) && pair[1]==&lab_st_session_class) ||
         (obj==st.transform[0] && pair[1]==&lab_st_location_class) ||
         (obj==st.transform[1] && pair[1]==&lab_st_media_class) ||
         (obj==st.app && pair[1]==&lab_st_app_class) ||
         (obj==st.restriction && pair[1]==&lab_st_restriction_class)));
    obj[0]=pair[1];
    return obj;
}
void lab_st_ignore(void) {}
void lab_st_store(void **slot,void *value) {
    EV_CHECK(!*slot && value);
    *slot=value;
}
void *lab_st_identity_session(void *identity) {
    EV_CHECK(identity==&st.identity[0] || identity==&st.identity[1]);
    return &st.batch[identity==&st.identity[1]];
}
void lab_st_register_domain(void *registry,void *cmd,void *obj,unsigned domain) {
    EV_CHECK(registry==&st.registry &&
        ((st.registered==0 && domain==6 && obj==st.transform[0]) ||
         (st.registered==1 && domain==7 && obj==st.transform[1]) ||
         (st.registered==2 && domain==1 && obj==&st.background) ||
         (st.registered==3 && domain==15 && obj==&st.items)));
    st.registered++;
}
void *lab_st_weak(void **dst,void *src) {
    EV_CHECK(src==lab_ev_app || src==st.app);
    return *dst=src;
}
void lab_st_copy(void **dst,void **src) { lab_st_weak(dst,*src); }
void *lab_st_load(void **src) { return *src; }
void lab_st_destroy(void **slot) {
    EV_CHECK(*slot==lab_ev_app);
    *slot=0;
    st.destroyed++;
}
void lab_st_set_handler(void *monitor,void *cmd,STBlock *block) {
    EV_CHECK(monitor==&ca.monitor && block->invoke==lab_st_handler && block->owner==lab_ev_app &&
             block->descriptor==&lab_st_descriptor && st.registered==4 && !st.handler);
    st.handler=block;
}
void lab_st_activate(void *monitor) {
    EV_CHECK(monitor==&ca.monitor && st.handler && !st.updates);
    if(!bad) st.handler->invoke(st.handler,&st.changed);
    st.handler=0;
}
void lab_st_modify(void *server,void *cmd,void *transform,unsigned domain,STBlock *block) {
    EV_CHECK(server==&ca.server && domain==7 && transform==st.transform[1] &&
             block->owner==lab_ev_app && block->invoke==lab_st_update && block->descriptor==&lab_st_descriptor);
    if(!bad) block->invoke(block,transform);
}
void *lab_st_current(void *monitor) {
    EV_CHECK(monitor==&ca.monitor && st.updates==1);
    return &st.current;
}
void lab_st_dynamic(void *resolver,void *cmd,void *attrs) {
    EV_CHECK(resolver==st.resolver[1] && attrs==(st.updates?&st.current:&st.changed));
    st.updates++;
}
void *lab_st_log(void) { return &st.log; }
unsigned lab_st_disabled(void *key) {
    EV_CHECK(key==&st.log || key==&lab_st_feature);
    return 0;
}
void *lab_st_sensor(void *obj,void *cmd,void *server) {
    EV_CHECK(obj==&st.sensor && server==&ca.server);
    return obj;
}
void *lab_st_telephony(void *obj,void *cmd,void *phone,void *radio,void *server,void *device) {
    EV_CHECK(obj==&st.telephony && phone==&st.phone && radio==&st.radio && server==&ca.server && device==&st.device);
    return obj;
}
void lab_st_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned expected[]={0x2b842f50,0x2b842f54,0x2b8430e8,0x2b8430ec,0x2b845120,0x2b845124};
    EV_CHECK(st.traces<6 && code==expected[st.traces] && !(a|b|c|d));
    st.traces++;
}

// Local process-monitor and application-library configuration.
void lab_st_source(void **slot,void *val) {
    EV_CHECK(slot==&st.restriction[1] && val==st.app);
    lab_st_store(slot,val);
}
void *lab_st_create_monitor(void *cls,void *cmd,STBlock *block) {
    EV_CHECK(cls==&lab_st_monitor_class && block->owner==st.app && block->invoke==lab_st_monitor &&
             block->descriptor==&lab_st_descriptor && !st.events);
    if(!bad) block->invoke(block,&st.monitor);
    EV_CHECK(st.events==3);
    return &st.monitor;
}
void lab_st_events(void *obj,void *cmd,unsigned events) {
    EV_CHECK(obj==&st.monitor && events==2 && !st.events);
    st.events++;
}
void *lab_st_predicate(void *cls) {
    EV_CHECK(cls==&lab_st_predicate_class);
    return &st.predicate;
}
void *lab_st_array(void *cls,void *cmd,void **values,uintptr_t count) {
    EV_CHECK(cls==&lab_st_array_class && count==1 && values[0]==&st.predicate);
    return &st.list;
}
void lab_st_predicates(void *obj,void *cmd,void *list) {
    EV_CHECK(obj==&st.monitor && st.events==1 && list==&st.list);
    st.events++;
}
void lab_st_service(void *obj,void *cmd,unsigned service) {
    EV_CHECK(obj==&st.monitor && st.events==2 && service==33);
    st.events++;
}
void *lab_st_keys(void *cls) {
    EV_CHECK(cls==&lab_st_record_class);
    return &st.keys;
}
void lab_st_prefetch(void *cls,void *cmd,void *keys) {
    EV_CHECK(cls==&lab_st_store_class && keys==&st.keys && !st.configured);
    st.configured++;
}
void lab_st_info(void *config,void *cmd,void *cls) {
    EV_CHECK(config==&st.config && cls==&lab_st_info_class && st.configured==1);
    st.configured++;
}
void lab_st_placeholder_class_set(void *config,void *cmd,void *cls) {
    EV_CHECK(config==&st.config && cls==&lab_st_placeholder_class && st.configured==2);
    st.configured++;
}
void lab_st_concurrent(void *config,void *cmd,unsigned enabled) {
    EV_CHECK(config==&st.config && enabled==1 && st.configured==3);
    st.configured++;
}
unsigned lab_st_login(void *cls) {
    EV_CHECK(cls==&lab_st_login_class);
    return 0;
}
void *lab_st_domain(STRecord *record) { return 0; }
unsigned lab_st_restricted(STRecord *record) {
    st.restricted++;
    return record->restricted;
}
unsigned lab_st_always(void *controller,void *cmd,STRecord *record) {
    EV_CHECK(controller==st.app && record->restricted);
    st.exceptions++;
    return record->exception;
}
static void st_filter(void *config,STFilter *block,unsigned placeholder) {
    EV_CHECK(config==&st.config && st.configured==4 && st.filters==placeholder &&
             block->owner==st.app && block->descriptor==&lab_st_descriptor &&
             block->invoke==(placeholder?lab_st_placeholder:lab_st_installed));
    for(unsigned i=0;i<4 && !bad;i++) {
        STRecord *record=&st.records[i];
        unsigned accepted=block->invoke(block,record);
        EV_CHECK(accepted==(i!=2));
        if(placeholder) record->placeholder=accepted;
        else record->installed=accepted;
    }
    st.filters++;
}
void lab_st_install(void *config,void *cmd,STFilter *block) { st_filter(config,block,0); }
void lab_st_place(void *config,void *cmd,STFilter *block) { st_filter(config,block,1); }
void *lab_st_library_init(void *obj,void *cmd,void *config) {
    EV_CHECK(obj==&st.library && config==&st.config && st.filters==2 && st.restricted==8 && st.exceptions==4);
    return obj;
}
static STRecord *st_record(const char *key) {
    for(unsigned i=0;i<4;i++)
        if(st.records[i].installed && !strcmp(key,st.records[i].identifier)) return &st.records[i];
    return 0;
}
const char *lab_st_system_id(void) { return "com.apple.springboard"; }
STRecord *lab_st_find(void *library,void *cmd,const char *key) {
    EV_CHECK(library==&st.library && !strcmp(key,lab_st_system_id()));
    return st_record(key);
}
void lab_st_lock(void *slot) {
    EV_CHECK(slot==&st.app[2] && !st.locked && !st.app[2]);
    st.locked=1;
}
STRecord *lab_st_dictionary(void *dict,void *cmd,const char *key) {
    EV_CHECK(dict==&st.dict[0] && st.locked);
    st.lookups++;
    return st_record(key);
}
void lab_st_unlock(void *slot) {
    EV_CHECK(slot==&st.app[2] && st.locked);
    st.locked=0;
}

// Each resolver owns an independent one-entry cache.
const char *lab_st_key(void *session,const char *entity) {
    EV_CHECK(session==st.session[0] || session==st.session[1]);
    return entity;
}
STRecord *lab_st_cached(STCache *cache,void *cmd,const char *key) {
    EV_CHECK(cache==&st.cache[0] || cache==&st.cache[1]);
    if(!cache->value || strcmp(cache->value->identifier,key)) return 0;
    st.hits++;
    return cache->value;
}
STRecord *lab_st_resolve_miss(void **resolver,void *cmd,const char *key) {
    EV_CHECK(resolver==st.resolver[0] || resolver==st.resolver[1]);
    STRecord *result=st_record(key);
    if(result) {
        STCache *cache=resolver[5];
        cache->value=result;
        st.misses++;
    } else st.unknown++;
    return result;
}
static int st_finish(void) {
    REQUIRE(!bad && st.traces==6 && st.registered==4 && st.updates==2 && st.destroyed==2 && !st.handler);
    REQUIRE(ev_slot(1208)==st.resolver[0] && ev_slot(1200)==st.resolver[1] &&
            ev_slot(1224)==st.transform[0] && ev_slot(1232)==st.transform[1] &&
            ev_slot(1216)==&st.background && ev_slot(1240)==&st.items);
    REQUIRE(ev_slot(1744)==&st.phone && ev_slot(1752)==&st.radio && ev_slot(1768)==&st.device &&
            ev_slot(1776)==&st.telephony && ev_slot(1784)==&st.sensor && ev_slot(2360)==st.app);
    REQUIRE(st.dicts==2 && st.app[1]==&st.dict[0] && st.app[3]==&st.dict[1] && st.app[5]==st.restriction &&
            st.restriction[1]==st.app && st.restriction[2]==ev_slot(1744) && st.app[7]==&st.library &&
            st.app[8]==&st.records[0] && st.app[11]==&st.semaphore && st.app[12]==&st.set && st.app[13]==&st.monitor);
    REQUIRE(st.sessions==2 && st.resolvers==2 && st.events==3 && st.filters==2);
    for(unsigned i=0;i<4;i++) {
        STRecord *record=&st.records[i];
        REQUIRE(record->installed==(i!=2) && record->placeholder==(i!=2));
        REQUIRE(lab_st_lookup(st.app,0,record->identifier)==(i==2?0:record) && !st.locked);
    }
    for(unsigned i=0;i<2;i++) {
        void **session=st.session[i];
        REQUIRE(st.transform[i][1]==session && session[2]==st.resolver[i] &&
                session[3]==&st.batch[i] && session[4]==&st.cache[i]);
        STRecord *record=&st.records[i];
        REQUIRE(lab_st_resolve(session,0,record->identifier)==record && st.cache[i].value==record);
        REQUIRE(lab_st_resolve(session,0,record->identifier)==record);
        REQUIRE(!lab_st_resolve(session,0,"lab.unknown") && st.cache[i].value==record);
    }
    REQUIRE(!bad && st.hits==2 && st.misses==2 && st.unknown==2 && st.lookups==4);
    return 1;
}
static void st_report(void) {
    say("LIBKERNEL SB status 16 domain registrations, 4 monitor callbacks, 8 media updates\n");
    say("LIBKERNEL SB entities 8 sessions, 8 cache hits, 8 resolved misses, 8 unknown\n");
    say("LIBKERNEL SB controller 4 providers shared, 4 monitor configurations, 4 library loads\n");
    say("LIBKERNEL SB filters 16 installed, 16 placeholder, 12 accepted per list, 16 locked lookups\n");
}
