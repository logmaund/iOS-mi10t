// Local endpoints for a bounded launch. Each pass owns one application,
// one run-loop source, and stable tokens for services outside the guest.
#include "system_lab.h"
#define EV_CHECK(e) do { if(!(e)) { if(!bad) { say("LIBKERNEL event failure "); \
    say_number(__LINE__); say("\n"); } bad=1; } } while(0)
typedef struct { unsigned flags,pad; uintptr_t once; } EvFlags;
EvFlags lab_ev_flags;
typedef struct { unsigned char bytes[16]; unsigned flags; unsigned pad[19]; uint64_t stamp; } EvInput;
_Static_assert(offsetof(EvInput,stamp)==96,"GraphicsServices event timestamp");
typedef void (*EvHandler)(EvInput *);
EvHandler lab_ev_handler;
extern void lab_ev_callback(EvInput *),lab_ev_register(EvHandler);
extern void lab_ev_open_source(void),lab_ev_close_source(void);
extern unsigned lab_ev_next_source(unsigned);

typedef struct EvBlock {
    void *isa;
    uintptr_t flags;
#ifdef __arm64e__
    void (* __ptrauth(0,1,0) invoke)(struct EvBlock *,void *);
#else
    void (*invoke)(struct EvBlock *,void *);
#endif
    void *descriptor;
    ClassRecord *owner;
} EvBlock;
extern void lab_ev_block(EvBlock *,void *);
extern Counter *lab_ev_shared(ClassRecord *);
const char lab_ev_touch[]="Touch";
const uintptr_t lab_ev_block_flags=0xc0000000,lab_ev_interval=UINT64_C(0x422d63c622000000);
const int lab_ev_fetch_offset=152,lab_ev_scene_offset=160,lab_ev_bits_offset=176,lab_ev_config_offset=224;
const int lab_ev_field50=792,lab_ev_field60=544,lab_ev_field69=1096,lab_ev_field78=1296,
          lab_ev_field86=536,lab_ev_field90=872,lab_ev_field97=760;
char lab_ev_storage,lab_ev_fetcher,lab_ev_descriptor,lab_ev_once_block,lab_ev_extension,
     lab_ev_responder,lab_ev_commit,lab_ev_accessing,lab_ev_observing,lab_ev_launch,lab_ev_log1,lab_ev_log2;
void *lab_ev_stack,*lab_ev_array,*lab_ev_callbacks,*lab_ev_prior,*lab_ev_modes,*lab_ev_mux_owner,
     *lab_ev_transaction,*lab_ev_orientation,*lab_ev_hash,*lab_ev_hearing,*lab_ev_sync,*lab_ev_collections[5];
Counter *lab_ev_app;
void **lab_ev_mode_ref;
static char default_mode;
static void *mode_value;
static struct {
    unsigned steps,components,collections,trace,old,notes,refs,depth,reads,iter,sent,ignored,frames,phase;
    unsigned char services[16],children[5],list[3],scene[64];
    void *workspace[5],*mode;
    EvInput *input;
    uint64_t stamp;
    bool held,stored,configured,initialized,attached,complete,closed;
} ev;
static void *ev_slot(size_t offset) {
    void *value;
    memcpy(&value,(char *)lab_ev_app+offset,sizeof(value));
    return value;
}
static void ev_assign(size_t offset,void *value) {
    memcpy((char *)lab_ev_app+offset,&value,sizeof(value));
}

#ifdef LAB_WORKSPACE
#include "workspace_lab.h"
#endif

void lab_ev_prepare(void *storage) {
#ifdef LAB_WORKSPACE
    ws_prepare();
#endif
    EV_CHECK(storage==&lab_ev_storage && lab_ev_handler==lab_ev_callback && !lab_ev_app &&
             !lab_ev_shared(kit.principal) && !lab_ev_modes && !lab_ev_launch && !lab_ev_observing);
    ev=(typeof(ev)){0};
    lab_ev_stack=ev.services;
    lab_ev_array=ev.services+1;
    lab_ev_callbacks=ev.services+2;
    lab_ev_mux_owner=ev.services+3;
    lab_ev_transaction=ev.services+4;
    lab_ev_orientation=ev.services+5;
    lab_ev_hash=ev.services+6;
    lab_ev_hearing=ev.services+7;
    lab_ev_sync=ev.services+8;
    mode_value=&default_mode;
    lab_ev_mode_ref=&mode_value;
}
void *lab_ev_alloc_fetcher(void *owner) {
    EV_CHECK(owner==&lab_ev_fetcher);
    return ev.services+9;
}
void lab_ev_qos(void *loop,unsigned qos,unsigned flags,uintptr_t extra) {
    EV_CHECK(loop==ev.services+10 && qos==33 && !flags && !extra && !ev.configured);
    ev.configured=true;
}
void *lab_ev_fetch(void *receiver,EvBlock *block) {
    EV_CHECK(receiver==ev.services+9 && block->flags==lab_ev_block_flags && block->invoke==lab_ev_block &&
             block->descriptor==&lab_ev_descriptor && block->owner==kit.principal);
    block->invoke(block,ev.services+10);
    return receiver;
}
ClassRecord *lab_ev_get_class(ClassRecord *cls) {
    EV_CHECK(cls==kit.principal);
    return cls;
}
void lab_ev_once(EvFlags *state,void *block) {
    EV_CHECK(state==&lab_ev_flags && block==&lab_ev_once_block && !kit.runs &&
             state->flags==1 && !state->once);
    state->once=UINTPTR_MAX;
}
void lab_ev_event_init(unsigned system) {
    EV_CHECK(system==1 && lab_ev_flags.flags==1 && lab_ev_flags.once==UINTPTR_MAX &&
             !lab_ev_extension && ev.configured);
    lab_ev_open_source();
}
void *lab_ev_create(void *allocator,uintptr_t capacity,void *callbacks) {
    EV_CHECK(!allocator && !capacity && callbacks==lab_ev_callbacks && !lab_ev_modes);
    return &ev.mode;
}
void lab_ev_append(void **stack,void *mode) {
    EV_CHECK(stack==&ev.mode && !*stack && mode==&default_mode);
    *stack=mode;
    ev.depth=1;
}
void lab_ev_stop_prior(void *loop) { EV_CHECK(!loop && ev.depth==1); }
void lab_ev_status(ClassRecord *cls) { EV_CHECK(cls==kit.principal && ev.mode==&default_mode); }
void *lab_ev_collection(void *owner) {
    EV_CHECK(ev.collections<3 && owner==(ev.collections==0?lab_ev_array:
             ev.collections==1?(void *)&lab_ev_responder:(void *)&lab_ev_commit));
    return &ev.list[ev.collections++];
}
void lab_ev_old_arg(void *prior) {
    EV_CHECK(!prior);
    ev.old++;
}
void lab_ev_trace(unsigned id,uintptr_t arg,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned codes[]={0x2b8700d8,0x2b844f68,0x2b844f6c,0x2b8700dc,0x2b8700d8,0x2b8700dc,0x2b870168};
    static const unsigned args[]={2,0,0,2,3,3,51};
    EV_CHECK(ev.trace<7 && codes[ev.trace]==id && args[ev.trace]==arg && !(b|c|d));
    ev.trace++;
}
Counter *lab_ev_alloc(ClassRecord *cls) {
    EV_CHECK(!lab_ev_app && cls==kit.principal && class_getInstanceSize(cls)==2384 && ev.trace==1);
    Counter *obj=malloc_type_calloc(1,2384,0x5342415050ull);
    if(!obj) __builtin_trap();
    obj->isa=cls;
    ev.refs=1;
    return obj;
}
Counter *lab_ev_hold_arg(Counter *obj) {
    EV_CHECK(obj && obj==lab_ev_app && ev.refs==1);
    ev.refs++;
    return obj;
}
Counter *lab_ev_super(void **pair,const char *selector) {
    EV_CHECK(pair[0]==lab_ev_app && pair[1]==kit.principal && selector==lab_kit_init_sel &&
             ev.refs==2 && !ev.initialized && object_getClass(lab_ev_app)==kit.principal);
    // Supply the inherited application state consumed by the original _run.
    ev.workspace[4]=ev.scene;
    ev_assign(160,ev.workspace);
    ev_assign(224,ev.services+11);
    ev.initialized=true;
    return lab_ev_app;
}
void *lab_ev_component(void *owner) {
    EV_CHECK(ev.components<5 && owner==(ev.components==0?lab_ev_orientation:
             ev.components<3?lab_ev_hash:ev.components==3?lab_ev_hearing:lab_ev_sync));
    return ev.children+ev.components++;
}
uintptr_t lab_ev_portrait(Counter *obj) {
    EV_CHECK(obj==lab_ev_app && ev.components==4);
    return 1;
}
void lab_ev_start_sync(void *operation) {
    // Record the requested operation without contacting a cloud service.
    EV_CHECK(operation==ev.children+4 && ev_slot(760)==operation);
    ev.steps++;
}
void lab_ev_release(Counter *obj) {
    EV_CHECK(obj==lab_ev_app && ev.refs==2 && ev.trace==4 && ev.steps==1 && ev.old==9 &&
             ev_slot(792)==ev.children && ev_slot(544)==ev.children+1 && ev_slot(1096)==ev.children+2 &&
             ev_slot(1296)==ev.children+3 && (uintptr_t)ev_slot(536)==1 && !ev_slot(872));
    ev.refs--;
}
void lab_ev_store(void **slot,void *fetcher) {
    EV_CHECK(slot==(void **)((char *)lab_ev_app+152) && !*slot && fetcher==ev.services+9 &&
             ev.collections==3 && lab_ev_collections[0]==ev.list &&
             lab_ev_collections[3]==ev.list+1 && lab_ev_collections[4]==ev.list+2);
    *slot=fetcher;
    ev.stored=true;
}
void lab_ev_pop(void *pool) {
    EV_CHECK(ev.stored && ev_slot(152)==ev.services+9 && lab_ev_shared(kit.principal)==lab_ev_app);
    ev.reads++;
    EV_CHECK(lab_kit_finish(kit.principal,pool));
}

void lab_ev_access(Counter *app) {
    EV_CHECK(app==lab_ev_app && lab_ev_accessing && ev.trace==5 && ev.refs==1);
}
void lab_ev_begin(void) {
    EV_CHECK(!lab_ev_accessing && ev.trace==6 && ev.initialized);
}
void lab_ev_note(Counter *app,unsigned index) {
    EV_CHECK(app==lab_ev_app && index==ev.notes && index<11);
    ev.notes++;
}
unsigned lab_ev_multi(void *config) {
    EV_CHECK(config==ev.services+11 && lab_ev_observing && ev.notes==11);
    return (kit.runs-1)&1;
}
unsigned lab_ev_lock(void *config) {
    EV_CHECK(config==ev.services+11);
    return (kit.runs-1)>>1;
}
ClassRecord *lab_ev_class(Counter *app) {
    EV_CHECK(app==lab_ev_app);
    return object_getClass(app);
}
void *lab_ev_scene_arg(void *scene) {
    EV_CHECK(scene==ev.scene && !ev.scene[56]);
    return scene;
}
void lab_ev_scene_drop(void *scene) { EV_CHECK(scene==ev.scene && ev.scene[56]==1); }
unsigned lab_ev_plugin(ClassRecord *cls) {
    EV_CHECK(cls==kit.principal && !lab_ev_launch);
    return 0;
}
void *lab_ev_mux(void *owner) {
    EV_CHECK(owner==lab_ev_mux_owner && lab_ev_launch);
    return ev.services+12;
}
unsigned lab_ev_delay(void *mux) {
    EV_CHECK(mux==ev.services+12);
    return 0;
}
void lab_ev_mux_arg(void *mux) { EV_CHECK(mux==ev.services+12); }
void lab_ev_complete(Counter *app) {
    uint64_t flags;
    memcpy(&flags,(char *)app+184,sizeof(flags));
    EV_CHECK(app==lab_ev_app && flags==((uint64_t)(kit.runs-1)<<47) &&
             ev.scene[56]==1 && ev.notes==11 && lab_ev_launch && !ev.complete);
#ifdef LAB_WORKSPACE
    EV_CHECK(ws_connect());
#endif
    ev.complete=true;
}
uintptr_t lab_ev_count(void **stack) {
    EV_CHECK(stack==&ev.mode && ev.depth==1 && ev.trace==7 && ev.complete);
    return ev.depth;
}
void *lab_ev_at(void **stack,uintptr_t index) {
    EV_CHECK(stack==&ev.mode && !index);
    return *stack;
}

// Event timestamps come from synthetic records. Keep frame checks independent
// of the host clock and distinguish the ignored interaction from a silent drop.
double lab_ev_clock(void) { return (double)ev.stamp; }
double lab_ev_budget(void) { return 0.125; }
void *lab_ev_frame(void *owner,void *cmd,unsigned reason,double start,double deadline) {
    (void)cmd;
    EV_CHECK(owner==lab_ev_transaction && ev.input && reason==32 && start==(double)ev.stamp &&
             deadline==start+0.125 && ev.phase==0);
    ev.phase++;
    return ev.services+13;
}
double lab_ev_time(uint64_t stamp) {
    EV_CHECK(stamp==ev.stamp);
    return (double)stamp;
}
void lab_ev_input(void *owner,void *cmd,void *token,double timestamp) {
    (void)cmd;
    EV_CHECK(owner==lab_ev_transaction && token==ev.services+13 &&
             ev.phase==1 && timestamp==(double)ev.stamp);
    ev.phase++;
}
void *lab_ev_event(Counter *app) {
    EV_CHECK(app==lab_ev_app && ev.phase==2 && !ev.held);
    ev.held=true;
    return ev.services+14;
}
void lab_ev_set(void *event,void *cmd,EvInput *raw) {
    (void)cmd;
    EV_CHECK(event==ev.services+14 && ev.held && raw==ev.input && !ev.attached);
    ev.attached=true;
}
char *lab_ev_debug(const char *name,char *slot) {
    EV_CHECK(name==lab_ev_touch && (slot==&lab_ev_log1 || slot==&lab_ev_log2));
    return slot;
}
unsigned lab_ev_ignore(Counter *app) {
    EV_CHECK(app==lab_ev_app && ev.attached);
    return ev.iter==1;
}
unsigned lab_ev_interaction(Counter *app,void *cmd,EvInput *raw) {
    (void)cmd;
    EV_CHECK(app==lab_ev_app && raw==ev.input && ev.iter==1 && ev.phase==2);
    ev.ignored++;
    ev.phase++;
    return 1;
}
void lab_ev_send(Counter *app,void *cmd,void *event) {
    (void)cmd;
    EV_CHECK(app==lab_ev_app && event==ev.services+14 && ev.attached && ev.held &&
             ev.iter!=1 && ev.phase==2 && ev.input->stamp==ev.stamp);
#ifdef LAB_WORKSPACE
    EV_CHECK(ws_deliver(ev.sent));
#endif
    ev.sent++;
    ev.phase++;
}
void lab_ev_drop_arg(void *event) {
    EV_CHECK(event==ev.services+14 && ev.phase==3 && ev.held && ev.attached);
    ev.held=ev.attached=false;
}
void lab_ev_frame_end(void *owner,void *cmd,void *token) {
    (void)cmd;
    EV_CHECK(owner==lab_ev_transaction && token==ev.services+13 && !ev.held && ev.phase==3);
    ev.frames++;
    ev.phase=0;
}
unsigned lab_ev_pump(void *mode,unsigned once,double interval) {
    uint64_t bits;
    memcpy(&bits,&interval,sizeof(bits));
#ifdef LAB_SCENE_QUEUE
    if(ev.iter==3) {
        EV_CHECK(mode==&default_mode && !once && bits==lab_ev_interval && !ev.closed &&
                 lab_ev_handler==lab_ev_callback && !ev.input && !ev.held && !ev.phase);
        if(bad) return 1;
        EV_CHECK(lifecycle_pump());
        if(bad) return 1;
        if(lifecycle.received<8) return 0;
        lab_ev_close_source();
        ev.closed=true;
        return 1;
    }
#endif
    EV_CHECK(mode==&default_mode && !once && bits==lab_ev_interval && ev.iter<3 &&
             !ev.closed && lab_ev_handler==lab_ev_callback);
    if(bad) return 1;
    unsigned source=lab_ev_next_source(ev.iter);
    EV_CHECK(source==(ev.iter==1?32:31));
    ev.stamp=1000+ev.iter*100+source;
    EvInput event={.stamp=ev.stamp};
    ev.input=&event;
    lab_ev_handler(&event);
    ev.input=NULL;
    ev.iter++;
    EV_CHECK(ev.frames==ev.iter && !ev.held && !ev.attached && !ev.phase);
    if(ev.iter<3) return 0;
#ifdef LAB_SCENE_QUEUE
    EV_CHECK(lifecycle_begin());
    return bad?1:0;
#else
    lab_ev_close_source();
    ev.closed=true;
    return 1;
#endif
}
int lab_ev_finish(void) {
    REQUIRE(!bad && ev.closed && ev.complete && ev.iter==3 && ev.frames==3 && ev.sent==2 &&
            ev.ignored==1 && ev.refs==1 && ev.reads==1 && lab_ev_shared(kit.principal)==lab_ev_app);
#ifdef LAB_WORKSPACE
    REQUIRE(ws_close());
#endif
    lab_ev_register(NULL);
    REQUIRE(!lab_ev_handler);
    lab_ev_modes=ev.mode=NULL;
    lab_ev_launch=lab_ev_observing=0;
    memset(lab_ev_collections,0,sizeof(lab_ev_collections));
    free(lab_ev_app);
    lab_ev_app=NULL;
#ifdef LAB_DELEGATE_CONTEXT
    REQUIRE(lab_delegate_source(lab_ev_app,NULL)==NoPrincipal);
#endif
    return !lab_ev_shared(kit.principal);
}
static void lab_ev_report(void) {
#ifdef LAB_WORKSPACE
    ws_report();
#endif
    say("LIBKERNEL SB events 4 SpringBoard instances, 4 init calls, 8 shared reads, 4 releases\n");
    say("LIBKERNEL SB events 4 workloops, 44 observer requests, 4 default modes, 4 bounded stops\n");
    say("LIBKERNEL SB events 8 timers, 4 user signals, 12 callbacks, 8 sent, 4 ignored, 12 frames closed\n");
}
#undef EV_CHECK
