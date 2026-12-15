// Chrono service boundary for the relocated 24A446 methods. All objects and
// queues are private to this process. The extension records are fixtures.
#include "system_lab.h"
#define CH(e) do { if(!(e)) record_error(__LINE__); } while(0)
const char lab_ch_label[]="com.apple.chronoservices.SBChronoApplicationProcessStateObserver";
const char lab_ch_start_label[]="com.apple.chronoservices.SBChronoApplicationProcessStateObserver-init";
const char lab_point_name[]="com.apple.widgetkit-extension",lab_prior_name[]="previousProcessState";
const char *lab_prior_key;
const uintptr_t lab_ch_off8=8,lab_ch_off9=9,lab_ch_off10=10,lab_ch_off11=11,
                lab_ch_off16=16,lab_ch_off24=24,lab_ch_off32=32,lab_byref_flags=0x2020000000;
LabUnfair lab_host_lock;
unsigned char lab_host_byte;
static char classes[11];
void *lab_ch_class,*lab_cho_class,*lab_widget_class,*lab_control_class,*lab_provider_class,
     *lab_connection_class,*lab_event_class,*lab_set_class,*lab_ls_class,*lab_bls_class,*lab_bls_runtime;
char lab_edu,lab_filter_token,lab_ch_block;
uintptr_t lab_ch_token,lab_ch_desc[3];

// Apple writes the predicate and observer fields directly. Keep the test
// reference counts outside the largest (88-byte) instance layout.
typedef struct Ch {
    void *isa;
    struct Ch *fields[10];
    unsigned refs,count;
} Ch;
_Static_assert(__builtin_offsetof(Ch,refs)==88,"Chrono object storage");
enum { Observer,Settings,Widgets,Controls,Provider,Events,Connection,Attr,Normal,High,
       Changes,Startup,ExtensionSet,Array,Unique,Notice,Application,Info,Prior,Current,Bundle,
       Record,Records,Filtered,Point,Identifier,Container,Local,Extension,Ordered,Buttons,ChCount };
static Ch objects[ChCount];
#define OBJ(k) (&objects[k])
Ch *lab_ch_value;
static unsigned seen,warmups,queue_count,connections,attached,delivered,looked_up,selected_widgets,entered;
static unsigned scenario,host_clear,host_set;
static void *deferred[8];
static unsigned nd;
void lab_ch_defer(void *o) {
    if(nd>=8) { record_error(__LINE__); return; }
    deferred[nd++]=o;
}
Ch *lab_ch_hold(Ch *o) {
    if(o) {
        if((uintptr_t)o<(uintptr_t)objects || (uintptr_t)o>=(uintptr_t)(objects+ChCount) ||
           ((uintptr_t)o-(uintptr_t)objects)%sizeof(Ch)) { record_error(__LINE__); return NULL; }
        o->refs++;
    }
    return o;
}
void lab_ch_drop(Ch *o) {
    if(!o) return;
    if(!o->refs) record_error(__LINE__);
    else o->refs--;
}
extern Ch *lab_ch_init(Ch *),*lab_event_init(Ch *);
extern void lab_ch_make(void *),lab_ch_warm(void *),lab_ch_notify(void *),lab_ch_change(Ch *,uintptr_t,Ch *);
extern unsigned lab_ch_filter_one(void *,Ch *),lab_host_read(void *);
extern void lab_schedule_chrono(unsigned);
void lab_once_ch(uintptr_t *token,void *block) {
    CH(token==&lab_ch_token && block==&lab_ch_block);
    dispatch_once_f(token,block,lab_ch_make);
}
Ch *lab_ch_alloc(void *cls) {
    unsigned index=cls==lab_widget_class?Widgets:cls==lab_control_class?Controls:
                   cls==lab_cho_class?Settings:cls==lab_provider_class?Provider:
                   cls==lab_event_class?Events:Observer;
    Ch *o=OBJ(index);
    CH(!o->isa && !o->refs && (index!=Observer || cls==lab_ch_class));
    o->isa=cls;
    if(index==Widgets || index==Controls) memset(o->fields,0xff,16);
    return lab_ch_hold(o);
}
Ch *lab_ch_new(void *cls) {
    CH(cls==lab_ch_class);
    return lab_ch_init(lab_ch_alloc(cls));
}
void lab_ch_previous(void *o,void *old) {
    CH(!old && lab_ch_value==OBJ(Observer) && o==lab_ch_value);
}
void lab_ch_seen(Ch *o) {
    CH(o==lab_ch_value && o==OBJ(Observer) && lab_ch_token==UINTPTR_MAX && seen==pass);
    seen++;
}
Ch *lab_ch_super(void **pair,const char *name) {
    Ch *o=pair[0];
    CH(name==lab_init_name && o && o->isa==pair[1] && o->refs==1);
    return o;
}
Ch *lab_ch_connection(void *cls) {
    CH(cls==lab_connection_class && connections<2);
    connections++;
    return OBJ(Connection);
}
Ch *lab_ch_attach(Ch *o,uintptr_t cmd,Ch *channel,Ch *options,void *edu) {
    CH(o==OBJ(Provider) && options==OBJ(Settings) && edu==&lab_edu && channel==OBJ(Connection));
    CH(options->fields[0]==OBJ(Controls) && options->fields[1]==OBJ(Widgets));
    CH(!OBJ(Widgets)->fields[0] && !((unsigned char *)OBJ(Widgets))[16]);
    unsigned char *ctl=(unsigned char *)OBJ(Controls);
    CH(!ctl[8] && ctl[9]==1 && !ctl[10] && !ctl[11]);
    CH(((unsigned char *)options)[24]==1 && !options->fields[3]);
    o->fields[0]=lab_ch_hold(channel);
    o->fields[1]=lab_ch_hold(options);
    attached++;
    return o;
}
Ch *lab_event_new(void *cls) {
    CH(cls==lab_event_class);
    return lab_event_init(lab_ch_alloc(cls));
}
Ch *lab_ch_attach_event(Ch *o,uintptr_t cmd,Ch *channel) {
    CH(o==OBJ(Events) && channel==OBJ(Connection));
    o->fields[0]=lab_ch_hold(channel);
    return o;
}
Ch *lab_ch_attrs(void *attr,unsigned freq) {
    CH(!attr && freq==1 && !OBJ(Attr)->refs);
    return lab_ch_hold(OBJ(Attr));
}
Ch *lab_ch_qos(Ch *attr,unsigned qos,int relative) {
    CH(attr==OBJ(Attr) && !relative && qos==(queue_count?25:21));
    return lab_ch_hold(queue_count?OBJ(High):OBJ(Normal));
}
Ch *lab_ch_queue(const char *label,Ch *attr) {
    CH(queue_count<2 && label==(queue_count?lab_ch_start_label:lab_ch_label));
    CH(attr==(queue_count?OBJ(High):OBJ(Normal)) && attr->refs==1);
    return lab_ch_hold(queue_count++?OBJ(Startup):OBJ(Changes));
}

// Copy the typed invoke slot explicitly so ARM64e signs the destination.
// The 40-byte warmup block has no second capture.
static Task pending_ch;
void lab_ch_submit(Ch *queue,Task *block) {
    int warm=queue==OBJ(Startup);
    CH(queue->refs && !pending_ch.first && !lab_lang_running() && block->flags==0xc0000000);
    CH(block->first==OBJ(Observer) && (warm || queue==OBJ(Changes)));
    CH(block->invoke==(warm?lab_ch_warm:lab_ch_notify));
    CH(block->descriptor==(warm?lab_ch_desc:lab_image_desc));
    pending_ch.invoke=block->invoke;
    pending_ch.first=lab_ch_hold(block->first);
    pending_ch.second=warm?NULL:lab_ch_hold(block->second);
    lab_ch_hold(queue);
}
Ch *lab_ch_extensions(Ch *o) {
    CH(o==OBJ(Provider) && lab_lang_running() && !warmups);
    return OBJ(ExtensionSet);
}
Ch *lab_ch_array(Ch *o) {
    CH(o==OBJ(ExtensionSet) && o->refs);
    Ch *array=OBJ(Array);
    array->fields[0]=array->fields[2]=OBJ(Container);
    array->fields[1]=OBJ(Local);
    array->count=3;
    return array;
}
Ch *lab_ch_set(void *cls,uintptr_t cmd,Ch *array) {
    CH(cls==lab_set_class && array==OBJ(Array) && array->refs && array->count==3);
    Ch *set=OBJ(Unique);
    for(unsigned i=0;i<array->count;i++) {
        unsigned j=0;
        while(j<set->count && set->fields[j]!=array->fields[i]) j++;
        if(j==set->count) set->fields[set->count++]=array->fields[i];
    }
    return set;
}
void lab_ch_consume(Ch *o) {
    CH(o==OBJ(Unique) && o->count==2 && o->refs==1 && lab_lang_running());
    warmups++;
    lab_ch_drop(o);
}

// Six notifications cover exit, duplicate foreground, unrelated extension,
// existing widget, existing control and a missing descriptor requiring refresh.
Ch *lab_ch_object(Ch *n) {
    CH(n==OBJ(Notice) && lab_lang_running() && n->refs==2 && scenario==delivered);
    delivered++;
    return OBJ(Application);
}
Ch *lab_ch_info(Ch *n) { CH(n==OBJ(Notice)); return OBJ(Info); }
Ch *lab_ch_previous_state(Ch *info,uintptr_t cmd,const char *key) {
    CH(info==OBJ(Info) && key==lab_prior_name);
    return OBJ(Prior);
}
Ch *lab_ch_process(Ch *o) { CH(o==OBJ(Application)); return OBJ(Current); }
unsigned lab_ch_foreground(Ch *state) {
    CH(state==OBJ(Prior) || state==OBJ(Current));
    return state==OBJ(Prior)?scenario<2:scenario!=0;
}
Ch *lab_ch_bundle(Ch *o) { CH(o==OBJ(Application)); return OBJ(Bundle); }
Ch *lab_ch_record(void *cls) {
    CH(cls==lab_ls_class && scenario>=2 && !OBJ(Record)->refs);
    return lab_ch_hold(OBJ(Record));
}
Ch *lab_ch_lookup(Ch *o,uintptr_t cmd,Ch *bundle,unsigned placeholder,void *err) {
    CH(o==OBJ(Record) && bundle==OBJ(Bundle) && !placeholder && !err);
    looked_up++;
    return o;
}
Ch *lab_ch_records(Ch *o) { CH(o==OBJ(Record)); return OBJ(Records); }
Ch *lab_ch_filter(Ch *o,uintptr_t cmd,void *token) {
    CH(o==OBJ(Records) && token==&lab_filter_token);
    OBJ(Filtered)->count=lab_ch_filter_one(token,OBJ(Extension));
    return OBJ(Filtered);
}
Ch *lab_ch_point(Ch *obj) { CH(obj==OBJ(Extension)); return OBJ(Point); }
Ch *lab_ch_identifier(Ch *o) { CH(o==OBJ(Point)); return OBJ(Identifier); }
unsigned lab_ch_equal(Ch *o,const char *name) {
    CH(o==OBJ(Identifier) && name==lab_point_name);
    return !strcmp(scenario==2?"fixture.other-extension":"com.apple.widgetkit-extension",name);
}
unsigned long lab_ch_count(Ch *o) {
    CH(o==OBJ(Filtered) || o==OBJ(Ordered) || o==OBJ(Buttons));
    return o->count;
}
Ch *lab_ch_container(Ch *o,uintptr_t cmd,Ch *bundle) {
    CH(o==OBJ(Provider) && bundle==OBJ(Bundle) && scenario>=3);
    selected_widgets++;
    return OBJ(Container);
}
Ch *lab_ch_local(Ch *o) { CH(o==OBJ(Container)); return OBJ(Local); }
Ch *lab_ch_widgets(Ch *o) {
    CH(o==OBJ(Extension));
    OBJ(Ordered)->count=scenario==3;
    return OBJ(Ordered);
}
Ch *lab_ch_controls(Ch *o) {
    CH(o==OBJ(Extension) && scenario!=3);
    OBJ(Buttons)->count=scenario==4;
    return OBJ(Buttons);
}
typedef struct Scan {
    void *isa;
    uintptr_t flags;
#ifdef __arm64e__
    void (* __ptrauth(0,1,0) invoke)(struct Scan *,Ch *,uintptr_t,unsigned char *);
#else
    void (*invoke)(struct Scan *,Ch *,uintptr_t,unsigned char *);
#endif
    void *descriptor,*byref;
} Scan;
extern void lab_ch_scan(Scan *,Ch *,uintptr_t,unsigned char *);
void lab_ch_enumerate(Ch *o,uintptr_t cmd,Scan *block) {
    CH(o==OBJ(Local) && block->invoke==lab_ch_scan && block->descriptor==lab_ch_desc && block->byref);
    unsigned char stop=0;
    block->invoke(block,OBJ(Extension),0,&stop);
    CH(stop==(scenario==3 || scenario==4));
}
void lab_ch_dispose(void *p,unsigned flags) {
    // The synchronous enumeration never copies this byref to the heap.
    CH(flags==8 && ((void **)p)[1]==p && ((unsigned char *)p)[24]==(scenario!=5));
}
void lab_ch_enter(Ch *o,uintptr_t cmd,Ch *bundle) {
    CH(o==OBJ(Events) && bundle==OBJ(Bundle) && scenario==5 && !entered);
    entered++;
}

// Session and Persistent share the inherited Apple code, with independent
// stores, file managers and copied callbacks. The session backing directory
// is nested below the disposable fixture so it cannot affect cache scans.
const char lab_session_name[]="Session";
char lab_session_block;
uintptr_t lab_session_token;
Image *lab_session_value;
static Image session_image;
static Capture session_work;
static Store session_stores[2];
static Item session_path,session_provider;
static Options session_options;
static FileManager session_fm;
static char session_bridge,session_queue;
static unsigned session_refs,session_pending,session_resets,session_clears,session_live,session_removed;
extern void lab_session_make(void *),lab_session_invoke(void *);
void lab_once_session(uintptr_t *t,void *block) {
    CH(t==&lab_session_token && block==&lab_session_block);
    dispatch_once_f(t,block,lab_session_make);
}
Image *lab_session_alloc(void *cls) {
    CH(cls==lab_image_class && !session_image.isa);
    session_image.isa=cls;
    return &session_image;
}
const char *lab_session_name_hold(Image *o,uintptr_t cmd,const char *name) {
    CH(o==&session_image && name==lab_session_name);
    return name;
}
void lab_session_name_drop(const char *name) { CH(name==lab_session_name); }
Item *lab_session_new_provider(void *cls) {
    CH(cls==lab_current_class && !session_provider.refs);
    return &session_provider;
}
Options *lab_session_options(void *cls,uintptr_t cmd,Item *provider) {
    CH(cls==lab_options_class && provider==&session_provider && provider->refs==1);
    session_options.provider=lab_phold(provider);
    return &session_options;
}
void lab_session_options_drop(Options *o) {
    CH(o==&session_options && o->provider==&session_provider && o->provider->refs==1);
    lab_pdrop(o->provider);
    o->provider=NULL;
}
Image *lab_session_configure(Image *o,uintptr_t cmd,const char *name,Options *options) {
    CH(o==&session_image && name==lab_session_name && options==&session_options && !session_refs);
    o->name=name;
    o->path=&session_path;
    o->queue=&session_queue;
    for(unsigned j=0;j<2;j++) o->stores[j]=&session_stores[j];
    session_refs=1;
    return o;
}
void lab_session_previous(void *o,void *old) {
    CH(!old && o==&session_image && o==lab_session_value);
}
Image *lab_session_hold(Image *o) {
    CH(o==lab_session_value && o==&session_image && session_refs==1 && lab_session_token==UINTPTR_MAX);
    session_refs++;
    return o;
}
void lab_session_drop(Image *o) {
    CH(o==&session_image && session_refs==3);
    session_refs--;
}
void *lab_session_nil(Image *o,uintptr_t cmd,void *arg) {
    CH(o==&session_image && !arg);
    return NULL;
}
void lab_session_check(void *queue) { CH(queue==&session_queue && !lab_lang_running()); }
void lab_session_enqueue(void *queue,Capture *block) {
    CH(queue==&session_queue && block->invoke==lab_session_invoke && !block->completion);
    CH(block->flags==0xc0000000 && block->descriptor==lab_image_desc && block->image==&session_image);
    CH(!session_work.image && session_refs==2 && session_pending==pass);
    session_work.invoke=block->invoke;
    session_work.image=block->image;
    session_refs++;
    session_pending++;
}
void lab_session_memory(Store *store) {
    CH(lab_lang_running() && store==&session_stores[session_clears%2] && store->keys[0] && store->keys[1]);
    memset(store,0,sizeof(*store));
    session_clears++;
}
FileManager *lab_session_manager(void *cls) {
    CH(cls==lab_fm_class && !session_live && session_clears==session_pending*2);
    session_live=1;
    session_fm.isa=cls;
    session_fm.bridge=&session_bridge;
    return &session_fm;
}
unsigned lab_session_remove(void *o,uintptr_t cmd,Item *item,void *err) {
    if(o!=&session_bridge || !session_live || session_removed || err || item!=&session_path ||
       !lab_lang_running() || !delete_marker_dir(item->value) || !absent(item->value)) {
        record_error(__LINE__); return 0;
    }
    session_removed=1;
    return 1;
}
unsigned lab_session_create(void *o,uintptr_t cmd,Item *item,unsigned parents,void *attrs,void *err) {
    if(o!=&session_bridge || !session_live || !session_removed || err || attrs || parents!=1 ||
       item!=&session_path || !make_dir(item->value)) { record_error(__LINE__); return 0; }
    session_removed=0;
    session_resets++;
    return 1;
}
void lab_session_release(FileManager *o) {
    CH(o==&session_fm && session_live && !session_removed);
    session_live=0;
}
static int seed_chrono(void) {
    lab_ch_class=&classes[0]; lab_cho_class=&classes[1];
    lab_widget_class=&classes[2]; lab_control_class=&classes[3];
    lab_provider_class=&classes[4]; lab_connection_class=&classes[5];
    lab_event_class=&classes[6]; lab_set_class=&classes[7]; lab_ls_class=&classes[8];
    lab_bls_class=&classes[9]; lab_bls_runtime=&classes[10];
    lab_prior_key=lab_prior_name;
    lab_ch_desc[1]=40;
    CHECK(!nd && !pending_ch.first && !session_work.image && !lab_host_lock.owner);
    // Each pass models a fresh host registration while keeping the once tokens.
    lab_host_byte=0;
    CHECK(!lab_host_read(lab_bls_runtime) && !lab_host_lock.owner);
    host_clear++;
    CHECK(component(session_path.value,sb_dir.value,lab_session_name) && make_dir(session_path.value));
    CHECK(marker(session_path.value,leaf,1));
    for(unsigned j=0;j<2;j++) for(unsigned k=0;k<3;k++) session_stores[j].keys[k]=7+j*3+k;
    return 1;
}
void lab_ch_run(unsigned kind) {
    CH(lab_lang_running());
    if(kind==2) {
        CH(session_work.image==&session_image && session_refs==2);
        session_work.invoke(&session_work);
        session_work.image=NULL;
        session_refs--;
        return;
    }
    CH(pending_ch.first==OBJ(Observer) && pending_ch.second==(kind?OBJ(Notice):NULL));
    pending_ch.invoke(&pending_ch);
    lab_ch_drop(pending_ch.second);
    lab_ch_drop(pending_ch.first);
    lab_ch_drop(kind?OBJ(Changes):OBJ(Startup));
    pending_ch.first=pending_ch.second=NULL;
}
static int pump_chrono(unsigned kind) {
    CHECK(!lab_lang_pending() && !lab_lang_running());
    lab_schedule_chrono(kind);
    CHECK(lab_lang_pending());
    lab_lang_pump();
    CHECK(!errors && !lab_lang_pending() && !pending_ch.first);
    return 1;
}
int lab_ch_drain(unsigned i,void **frame) {
    CHECK(!errors && pass==i && nd==8 && seen==i+1);
    // Existing path/version checks release these exact objects at checkpoint.
    static const unsigned offsets[]={64,144,112,168,152,160,72,104};
    for(unsigned j=0;j<8;j++) CHECK(deferred[j]==frame[offsets[j]/8]);
    nd=0;
    CHECK(lab_host_read(lab_bls_runtime)==1 && lab_host_byte==1 && !lab_host_lock.owner);
    host_set++;
    CHECK(lab_ch_value==OBJ(Observer) && queue_count==2 && attached==1 && connections==2);
    CHECK(OBJ(Observer)->fields[0]==OBJ(Events) && OBJ(Observer)->fields[1]==OBJ(Provider));
    CHECK(OBJ(Observer)->fields[2]==OBJ(Changes));
    if(!i) {
        CHECK(!warmups && pending_ch.first==OBJ(Observer) && pump_chrono(0));
        for(scenario=0;scenario<6;scenario++) {
            lab_ch_change(lab_ch_value,0,OBJ(Notice));
            CHECK(delivered==scenario && pending_ch.second==OBJ(Notice));
            CHECK(pump_chrono(1) && delivered==scenario+1 && entered==(scenario==5));
        }
    }
    CHECK(warmups==1 && looked_up==4 && selected_widgets==3 && entered==1 && delivered==6);
    for(unsigned k=0;k<ChCount;k++) {
        unsigned refs=k==Connection?2:k<=Events || k==Changes?1:0;
        CHECK(objects[k].refs==refs);
    }
    CHECK(session_pending==i+1 && session_work.image && !session_provider.refs);
    CHECK(marker(session_path.value,leaf,0) && pump_chrono(2));
    CHECK(session_refs==1 && !session_work.image && !session_live && session_resets==i+1);
    CHECK(session_clears==2*session_resets && !session_removed);
    for(unsigned j=0;j<2;j++) for(unsigned k=0;k<3;k++) CHECK(!session_stores[j].keys[k]);
    CHECK(enumerate_files(session_path.value,&children,children_names) && !children.count);
    CHECK(marker(session_path.value,leaf,1) && marker(session_path.value,leaf,0));
    return !errors;
}
void lab_ch_report(void) {
    say("LIBKERNEL SB Chrono "); say_number(seen); say(" requests, 1 observer, "); say_number(queue_count);
    say(" queues, "); say_number(attached); say(" provider, "); say_number(warmups);
    say(" warmup, "); say_number(OBJ(Unique)->count); say(" unique containers\n");
    say("LIBKERNEL SB Chrono "); say_number(delivered); say(" changes, "); say_number(looked_up);
    say(" foreground transitions, "); say_number(selected_widgets); say(" widget matches, ");
    say_number(entered); say(" interaction\nLIBKERNEL SB Chrono 1 session cache, ");
    say_number(session_pending); say(" queued, "); say_number(session_clears);
    say(" memory clears, "); say_number(session_resets); say(" directory resets\n");
    say("LIBKERNEL SB Chrono Backlight host "); say_number(host_clear); say(" clear before, ");
    say_number(host_set); say(" set after, lock released\n");
}
#undef OBJ
#undef CH
