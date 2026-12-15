// Guest endpoints for the pinned 24A446 options block and UIKit startup.
// No connection to a system daemon, display, or watchdog is made here.
#define KIT_CHECK(expr) do { if(!(expr)) { if(!bad) { say("LIBKERNEL UIKit failure "); \
    say_number(__LINE__); say("\n"); } bad=1; } } while(0)

const char lab_kit_app_name[]="SpringBoard", lab_kit_init_sel[]="init";
const char lab_kit_watchdog[]="com.apple.springboard.oswatchdog";
const char lab_kit_power[]="powerexperienced", lab_kit_timer[]="ReducedIdleTimer";
const char lab_kit_prewarm[]="ActivePrewarm";
char lab_fb_block,lab_fb_extra_block,lab_kit_async_block,lab_kit_once_block;
char lab_kit_owner0,lab_kit_owner1,lab_kit_owner2;
uintptr_t lab_kit_token;
unsigned lab_kit_mode;
ClassRecord *lab_fb_class;

typedef struct {
    void *isa;
    unsigned char flags[4];
    const char *watch;
    double interval;
    void *registration;
} ShellOptions;
_Static_assert(offsetof(ShellOptions,watch)==16 && offsetof(ShellOptions,interval)==24 &&
               offsetof(ShellOptions,registration)==32,"FrontBoard option layout");
static ShellOptions options;
static char fb_base,fb_log,fb_dependencies,fb_idle,kit_queue,kit_loaders[3];
void *lab_fb_base;
// The seven class requests plus the idle timer form a per-pass local registry.
static char services[8];
void *lab_fb_owner0,*lab_fb_owner1,*lab_fb_owner2,*lab_fb_owner3,*lab_fb_owner4,*lab_fb_owner5,*lab_fb_owner6;
static struct {
    unsigned runs,once,stage,held,copies,released,logs,trace,registered,deps;
    unsigned names,preload,requested,lookups,features;
    void *pending;
    ClassRecord *principal;
} kit;

extern ShellOptions *lab_fb_init(ShellOptions *,const char *);
extern void lab_fb_cfg(void *,ShellOptions *),lab_fb_extra(void *);
extern int lab_fb_getdark(ShellOptions *);
extern double lab_fb_getsleep(ShellOptions *);
extern const char *lab_fb_getwatch(ShellOptions *);
extern void *lab_fb_getregister(ShellOptions *);
extern void lab_fb_watch(ShellOptions *,const char *,const char *);
extern void lab_fb_register(ShellOptions *,const char *,void *);

void *lab_fb_super(void **pair,const char *sel) {
    KIT_CHECK(pair[0]==&options && pair[1]==lab_fb_base && sel==lab_kit_init_sel);
    return pair[0];
}
void *lab_fb_hold(void *arg) {
    KIT_CHECK(arg==&options && !kit.held);
    kit.held++;
    return arg;
}
void lab_fb_drop(void *arg) {
    KIT_CHECK(arg==&options && kit.held==1);
    kit.held--;
}
int lab_fb_feature(const char *owner,const char *flag) {
    KIT_CHECK(owner==lab_kit_power && flag==lab_kit_timer && kit.held && !kit.features);
    kit.features++;
    return kit.runs&1;
}
const void *lab_fb_copy(const void *arg) {
    // Global block and immutable string copies keep their identity.
    KIT_CHECK(kit.copies<4 && (kit.copies==0?arg==lab_kit_watchdog:
              kit.copies==1?arg==&lab_fb_extra_block:!arg));
    kit.copies++;
    return arg;
}
void lab_fb_replace(void *unused,const void *old) {
    (void)unused;
    KIT_CHECK(kit.released<4 && (kit.released<2?!old:
              kit.released==2?old==lab_kit_watchdog:old==&lab_fb_extra_block));
    kit.released++;
}
void *lab_fb_log(void) {
    KIT_CHECK(kit.logs==0);
    kit.logs++;
    return &fb_log;
}
int lab_fb_disabled(void *log) {
    KIT_CHECK(log==&fb_log && kit.logs==1);
    kit.logs++;
    return 0;
}
void lab_fb_end(void *item) {
    if(item==&fb_log) {
        KIT_CHECK(kit.logs==2);
        kit.logs=0;
    } else if(item==&fb_idle) {
        KIT_CHECK(kit.deps==3);
        kit.deps++;
    } else {
        KIT_CHECK(item==&fb_dependencies && kit.deps==4);
        kit.deps++;
    }
}
void *lab_fb_service(void *owner) {
    KIT_CHECK(kit.registered<8 && owner==services+kit.registered && !kit.logs);
    kit.registered++;
    return owner;
}
void *lab_fb_dependencies(ClassRecord *cls) {
    KIT_CHECK(cls && cls==lab_fb_class && !kit.deps && kit.registered==3);
    kit.deps++;
    return &fb_dependencies;
}
void *lab_fb_idle(void *deps) {
    KIT_CHECK(deps==&fb_dependencies && kit.deps==1);
    kit.deps++;
    return &fb_idle;
}
void lab_fb_publish(void *idle) {
    KIT_CHECK(idle==&fb_idle && kit.deps==2 && kit.registered==3);
    kit.deps++;
    lab_fb_service(services+3);
}
void lab_kit_trace(unsigned id,uintptr_t arg,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned ids[]={0x2b845198,0x2b84519c,0x2b844f64,0x2b870168,0x2b8700d8,0x2b8700d8,0x2b8700dc};
    static const unsigned args[]={0,0,0,50,53,30,30};
    KIT_CHECK(kit.trace<7 && ids[kit.trace]==id && args[kit.trace]==arg && !(b|c|d));
    kit.trace++;
}
void *lab_fb_start(void *block) {
    KIT_CHECK(block==&lab_fb_block && stops==kit.runs+1 && !kit.held && !kit.logs);
    lab_kit_mode=0;
    kit.stage=kit.trace=kit.registered=kit.deps=kit.features=kit.copies=kit.released=0;
    kit.preload=kit.requested=kit.lookups=0;
    kit.principal=NULL;
    lab_fb_class=lab_proxy_class(arguments[0]);
    lab_fb_base=&fb_base;
    lab_fb_owner0=services;
    lab_fb_owner1=services+1;
    lab_fb_owner2=services+2;
    lab_fb_owner3=services+4;
    lab_fb_owner4=services+5;
    lab_fb_owner5=services+6;
    lab_fb_owner6=services+7;
    options=(ShellOptions){.isa=&fb_base};
    KIT_CHECK(lab_fb_init(&options,lab_kit_init_sel)==&options && options.flags[1]==1 &&
              options.flags[3]==1 && !lab_fb_getdark(&options) && lab_fb_getsleep(&options)==1.0);
    lab_fb_cfg(block,&options);
    KIT_CHECK(!kit.held && kit.features==1 && lab_fb_getdark(&options)==1 &&
              lab_fb_getsleep(&options)==((kit.runs&1)?1.0:3.0));
    void *registration=lab_fb_getregister(&options);
    KIT_CHECK(lab_fb_getwatch(&options)==lab_kit_watchdog && registration==&lab_fb_extra_block);
    lab_fb_extra(registration);
    KIT_CHECK(kit.registered==8 && kit.deps==5 && kit.trace==2);
    lab_fb_watch(&options,NULL,NULL);
    lab_fb_register(&options,NULL,NULL);
    KIT_CHECK(!lab_fb_getwatch(&options) && !lab_fb_getregister(&options) &&
              kit.copies==4 && kit.released==4);
    return NULL;
}

const char *lab_kit_hold(const char *s) {
    KIT_CHECK(s==lab_kit_app_name && kit.names<5);
    kit.names++;
    return s;
}
const char *lab_kit_env(const char *key) {
    KIT_CHECK(key==lab_kit_prewarm && kit.names==2 && kit.trace==3);
    return kit.runs&1?"0":NULL;
}
void lab_kit_policy(unsigned a,unsigned b,uintptr_t c,unsigned d,uintptr_t e) {
    KIT_CHECK(a==3 && b==3 && c==UINTPTR_MAX && !d && e==(UINT64_C(1)<<63));
}
static void kit_initialize(void *block) {
    KIT_CHECK(block==&lab_kit_once_block && !kit.once);
    kit.once++;
}
void lab_kit_once(uintptr_t *token,void *block) {
    KIT_CHECK(token==&lab_kit_token && !kit.runs && !*token);
    dispatch_once_f(token,block,kit_initialize);
}
void *lab_kit_queue(uintptr_t qos,uintptr_t flags) {
    KIT_CHECK(qos==33 && !flags && kit.once==1 && lab_kit_token==UINTPTR_MAX && kit.names==4);
    return &kit_queue;
}
void lab_kit_submit(void *queue,void *block) {
    KIT_CHECK(queue==&kit_queue && block==&lab_kit_async_block && !kit.stage);
    kit.stage++;
}
void lab_kit_prepare(uintptr_t arg) {
    KIT_CHECK(!arg && kit.stage==1);
    kit.stage++;
}
unsigned lab_kit_state(void) {
    KIT_CHECK(kit.stage==2);
    kit.stage++;
    return 27u<<16; // SpringBoard LC_BUILD_VERSION SDK, iOS 27.0
}
void lab_kit_context(void) {
    KIT_CHECK(kit.stage==3 && lab_kit_mode==(27u<<16) && kit.trace==6);
    kit.stage++;
}
void *lab_kit_loader(void *cls) {
    void *owner=kit.preload==0?&lab_kit_owner0:kit.preload==1?&lab_kit_owner1:&lab_kit_owner2;
    KIT_CHECK(kit.stage==4 && kit.trace==7 && !kit.pending &&
              kit.preload<3 && cls==owner);
    if(bad) return NULL;
    kit.pending=kit_loaders+kit.preload;
    return kit.pending;
}
void lab_kit_preload(void *loader) {
    KIT_CHECK(loader && loader==kit.pending && kit.requested==kit.preload);
    kit.requested++;
}
void lab_kit_drop(void *item) {
    if(kit.pending) {
        KIT_CHECK(item==kit.pending && kit.requested==kit.preload+1);
        kit.pending=NULL;
        kit.preload++;
    } else {
        KIT_CHECK(item==lab_kit_app_name && kit.names==5 && kit.principal);
        kit.names--;
    }
}
void lab_kit_ready(void) {
    KIT_CHECK(!kit.pending && kit.preload==3 && kit.stage==4);
    kit.stage++;
}
uintptr_t lab_kit_length(const char *name) {
    KIT_CHECK(name==lab_kit_app_name && kit.stage==5);
    return strlen(name);
}
ClassRecord *lab_kit_resolve(const char *name) {
    KIT_CHECK(name==lab_kit_app_name && !strcmp(name,arguments[0]) && !arguments[1]);
    ClassRecord *cls=lab_proxy_class(name);
    KIT_CHECK(cls && cls==lab_fb_class && !kit.lookups);
    const char *parents[]={"UISystemShellApplication","UIApplication","UIResponder","NSObject"};
    for(unsigned i=0;i<4;i++) {
        cls=(ClassRecord *)objc_msgSend(cls,"superclass",0);
        KIT_CHECK(cls && cls==lab_proxy_class(parents[i]));
    }
    KIT_CHECK(!objc_msgSend(cls,"superclass",0));
    kit.lookups++;
    kit.principal=lab_proxy_class(name);
    return kit.principal;
}
int lab_kit_finish(ClassRecord *result,void *pool) {
    REQUIRE(result && result==kit.principal && kit.lookups==1 && pool && !kit.logs);
    REQUIRE(kit.names==4 && kit.stage==5 && kit.trace==7 && !bad);
    kit.names=0; // Both name pairs are references to the same immutable literal.
    objc_autoreleasePoolPop(pool);
    kit.runs++;
    return 1;
}
static void lab_kit_report(void) {
    say("LIBKERNEL SB FrontBoard 4 option blocks, 4 dark resets requested, sleep 1s twice and 3s twice\n");
    say("LIBKERNEL SB FrontBoard 4 watchdog names, 4 service blocks, 8 guest endpoints per pass\n");
    say("LIBKERNEL SB UIKit 4 UIApplicationMain entries, 1 once, 12 guest preload requests, 4 pools drained\n");
    say("LIBKERNEL SB UIKit SpringBoard -> UISystemShellApplication -> UIApplication -> UIResponder -> NSObject, 4 lookups\n");
}
#undef KIT_CHECK
