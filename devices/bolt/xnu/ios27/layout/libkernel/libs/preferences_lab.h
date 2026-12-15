// Late defaults are shared by the four launches. Services, controller storage
// and the requested recovery action are guest-local fixtures for each pass.
extern Counter *lab_local_object;
extern ClassRecord *lab_defaults_class;
extern void lab_pf_external_new(void *),lab_pf_shared_new(void *);
extern void *lab_pf_light(void *);
ClassRecord *lab_pf_external_class,*lab_pf_temperature_class,*lab_pf_security_class,*lab_pf_network_class;
Counter *lab_pf_external_object;
void *lab_pf_shared_object;
uintptr_t lab_pf_external_token,lab_pf_shared_token,lab_pf_temperature_token,
          lab_pf_security_token,lab_pf_network_token;
char lab_pf_external_block,lab_pf_shared_block,lab_pf_bag_class,lab_pf_controller_class,
     lab_pf_thermal_class,lab_pf_light_class,lab_pf_system_class,lab_pf_hash_class,lab_pf_map_class;
const int lab_pf_thermal_offset=2024,lab_pf_light_offset=1880,
          lab_pf_temperature_offset=336,lab_pf_security_offset=264,lab_pf_network_offset=56;

static struct {
    void *bag[8];
    Counter *external,*children[3];
    unsigned allocations,states,requests,launches;
} providers;
static struct {
    void *controller[2],*thermal[17],*light[10];
    char state,service,hash,map;
    unsigned warm,external,traces,reads,requests,finished;
    void *pool;
} pf;
static void pf_prepare(void) {
    memset(&pf,0,sizeof(pf));
    pf.pool=objc_autoreleasePoolPush();
    lab_pf_external_class=objc_getClass("SBExternalDefaults");
    lab_pf_temperature_class=objc_getClass("SBThermalDefaults");
    lab_pf_security_class=objc_getClass("SBSecurityDefaults");
    lab_pf_network_class=objc_getClass("SBExternalWifiDefaults");
    EV_CHECK(pf.pool && lab_local_object && lab_retain_count(lab_local_object)==1);
    EV_CHECK(lab_pf_external_class && lab_pf_temperature_class && lab_pf_security_class && lab_pf_network_class);
    EV_CHECK(!ev_slot(2024) && !ev_slot(1880) && providers.launches+1==ca.pass);
}
void lab_pf_once(uintptr_t *cell,void *block) {
    if(cell==&lab_pf_external_token) {
        EV_CHECK(!*cell && block==&lab_pf_external_block && !lab_pf_external_object);
        dispatch_once_f(cell,NULL,lab_pf_external_new);
        EV_CHECK(lab_pf_external_object && !providers.external);
        providers.external=lab_pf_external_object;
        providers.allocations++;
    } else {
        EV_CHECK(cell==&lab_pf_shared_token && block==&lab_pf_shared_block && !*cell);
        dispatch_once_f(cell,NULL,lab_pf_shared_new);
    }
}
void lab_pf_observe_local(Counter *obj) {
    EV_CHECK(obj==lab_local_object && !pf.warm && lab_retain_count(obj)==2);
    pf.warm=1;
}
Counter *lab_pf_send_external(void *cls) {
    EV_CHECK(cls==lab_defaults_class && pf.external<2 && pf.warm==pf.external+1);
    Counter *value=(Counter *)objc_msgSend(cls,"externalDefaults",0);
    EV_CHECK(value && value==providers.external && value!=lab_local_object);
    pf.external++;
    return value;
}
void lab_pf_observe_external(Counter *obj) {
    EV_CHECK(obj==providers.external && pf.external==1 && lab_retain_count(obj)==2);
    pf.warm=2;
}
void *lab_pf_bag_new(void *cls) {
    EV_CHECK(cls==&lab_pf_bag_class && !lab_pf_shared_object);
    providers.bag[0]=cls;
    return providers.bag;
}
void *lab_pf_alloc(void *cls) {
    if(cls==&lab_pf_controller_class) return pf.controller;
    EV_CHECK(cls==&lab_pf_thermal_class);
    return pf.thermal;
}
void *lab_pf_super(void **args,const char *sel) {
    EV_CHECK(sel==lab_kit_init_sel && ((args[0]==pf.controller && args[1]==&lab_pf_controller_class) ||
        (args[0]==pf.thermal && args[1]==&lab_pf_thermal_class) ||
        (args[0]==pf.light && args[1]==&lab_pf_light_class)));
    return args[0];
}
void *lab_pf_state(void *bag) {
    EV_CHECK(bag==providers.bag && bag==pf.controller[1] && pf.traces==3 && !pf.reads);
    pf.reads++;
    providers.states++;
    return &pf.state;
}
unsigned lab_pf_recovery(void *state) {
    EV_CHECK(state==&pf.state && pf.reads==1);
    return !(ca.pass&1);
}
void lab_pf_requested(void *obj) {
    EV_CHECK(obj==pf.controller && !(ca.pass&1) && pf.traces==4 && !pf.requests);
    pf.requests++;
    providers.requests++;
}
void lab_pf_end_controller(void) {
    EV_CHECK(pf.reads==1 && pf.requests==!(ca.pass&1) && pf.traces==3+2*pf.requests);
    pf.finished++;
}
void lab_pf_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned codes[]={0x2b844f7c,0x2b844ff8,0x2b844ffc,0x2b845168,0x2b84516c,
                                   0x2b843090,0x2b843094,0x2b840058};
    unsigned index=pf.traces++;
    if(index>=3 && (ca.pass&1)) index+=2;
    EV_CHECK(index<8 && code==codes[index] && !(a|b|c|d) && pf.warm==2);
}
void *lab_pf_new_light(void *cls) {
    EV_CHECK(cls==&lab_pf_light_class && ev_slot(2024)==pf.thermal);
    return lab_pf_light(pf.light);
}
void *lab_pf_system(void *cls) { EV_CHECK(cls==&lab_pf_system_class); return &pf.service; }
void lab_pf_weak(void **slot,void *value) {
    EV_CHECK(slot==pf.light+8 && !*slot && value==&pf.service);
    *slot=value;
}
void *lab_pf_hash(void *cls) { EV_CHECK(cls==&lab_pf_hash_class); return &pf.hash; }
void *lab_pf_map(void *cls) { EV_CHECK(cls==&lab_pf_map_class); return &pf.map; }

static Counter *pf_child(unsigned i,bool clear) {
    static const unsigned offsets[]={336,264,56};
    Counter *obj,*empty=NULL;
    unsigned char *slot=(unsigned char *)(i==2?providers.external:lab_local_object)+offsets[i];
    memcpy(&obj,slot,sizeof(obj));
    if(clear) memcpy(slot,&empty,sizeof(empty));
    return obj;
}
static int pf_finish(void) {
    REQUIRE(!bad && pf.finished==1 && pf.external==2 && pf.traces==6+2*pf.requests);
    REQUIRE(lab_pf_shared_object==providers.bag && lab_pf_shared_token==UINTPTR_MAX);
    REQUIRE(lab_pf_external_token==UINTPTR_MAX && providers.allocations==1);
    REQUIRE(lab_pf_temperature_token==UINTPTR_MAX && lab_pf_security_token==UINTPTR_MAX &&
            lab_pf_network_token==UINTPTR_MAX);
    REQUIRE(ev_slot(2024)==pf.thermal && pf.thermal[16]==rs.scene && ev_slot(1440)==rs.scene);
    REQUIRE(ev_slot(1880)==pf.light && pf.light[1]==&pf.hash && pf.light[6]==&pf.map && !pf.light[5]);
    REQUIRE(pf.light[8]==&pf.service && (uintptr_t)pf.light[9]==UINT64_C(0x3ff0000000000000));
    REQUIRE(lab_retain_count(lab_local_object)==3 && lab_retain_count(providers.external)==3);
    for(unsigned i=0;i<3;i++) {
        static const unsigned slots[]={12,13,11};
        Counter *child=pf_child(i,false);
        REQUIRE(child && child==pf.thermal[slots[i]] && lab_retain_count(child)==3);
        REQUIRE(child->isa==(i==0?lab_pf_temperature_class:i==1?lab_pf_security_class:lab_pf_network_class));
        REQUIRE((uintptr_t)pf.thermal[2+2*i]==UINT32_MAX);
        if(!providers.launches) providers.children[i]=child;
        REQUIRE(child==providers.children[i]);
        pf.thermal[slots[i]]=NULL;
        objc_release(child);
    }
    ev_assign(2024,NULL);
    ev_assign(1880,NULL);
    objc_autoreleasePoolPop(pf.pool);
    REQUIRE(lab_retain_count(lab_local_object)==1 && lab_retain_count(providers.external)==1);
    for(unsigned i=0;i<3;i++) REQUIRE(lab_retain_count(providers.children[i])==1);
    providers.launches++;
    return 1;
}
static int pf_release(void) {
    REQUIRE(providers.launches==4 && providers.states==4 && providers.requests==2);
    for(unsigned i=0;i<3;i++) {
        Counter *obj=pf_child(i,true);
        REQUIRE(obj==providers.children[i] && lab_retain_count(obj)==1);
        objc_release(obj);
        providers.children[i]=NULL;
    }
    objc_release(providers.external);
    providers.external=lab_pf_external_object=NULL;
    return 1;
}
static void pf_report(void) {
    say("LIBKERNEL SB preferences 8 local and 8 external sends, 1 external allocation, 3 lazy children reused\n");
    say("LIBKERNEL SB recovery 4 state reads, 2 skips, 2 requests observed in guest only\n");
    say("LIBKERNEL SB thermal 4 scene bindings, network thermal security, 3 sentinel fields\n");
    say("LIBKERNEL SB backlight 4 service bindings, 1 second interval, 4 weak tables and maps\n");
}
