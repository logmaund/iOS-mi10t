// Guest-only endpoints for real SpringBoard routing and visibility code.
typedef struct { unsigned priority,enabled; uintptr_t mask; char endpoint; } HBClient;
typedef struct { STRecord *record; unsigned visible,wanted; } HBRule;
typedef struct { void *record; unsigned char success,replaced,pad[6]; void *reason; } HBResult;
typedef void (*HBNotify)(void *,void *,void *,void *,void *);
extern void *lab_hb_button(void *),*lab_hb_layout(void *),*lab_hb_logger(void *),*lab_hb_date(void *);
extern void *lab_hb_get(void *),*lab_hb_map(void *,void *,unsigned,unsigned);
extern void lab_hb_set(void *,void *,void *),lab_hb_make_date(void),lab_hb_notify(void *,void *,void *,void *,void *);
extern unsigned lab_hb_consumers(void *);
extern unsigned lab_hb_press0(void *,void *,unsigned),lab_hb_press1(void *,void *,unsigned);
extern unsigned lab_hb_press2(void *,void *,unsigned),lab_hb_press3(void *,void *,unsigned);
extern DPList *lab_hb_hidden(void *);
extern void lab_hb_schedule(void *),lab_hb_drain(void),lab_lang_pump(void);
extern int lab_lang_pending(void),lab_lang_running(void);
extern void *lab_lang_main;
extern void lab_hb_work(STBlock *,void *),lab_hb_deliver(STBlock *,void *);

const int lab_hb_button_offset=2368,lab_hb_logger_offset=1488,lab_hb_layout_offset=2376;
const uintptr_t lab_hb_zero=0,lab_hb_warm=UINTPTR_MAX;
const char lab_hb_icon[]="com.apple.springboard.appIconVisibilityPreferencesChanged";
const char lab_hb_warning[]="_memoryWarningReceived",lab_hb_format_string[]="%@";
char lab_hb_button_class;
char lab_hb_date_class;
char lab_hb_logger_class;
char lab_hb_ui_class;
char lab_hb_layout_class;
char lab_hb_center_class;
char lab_hb_server_class;
char lab_hb_list_class;
char lab_hb_map_class;
char lab_hb_set_class;
char lab_hb_transaction_class;
char lab_hb_string_class;
char lab_hb_process_class;
char lab_hb_publisher_class;
char lab_hb_added,lab_hb_replaced,lab_hb_feature,lab_hb_descriptor;
void *lab_hb_auth_class,*lab_hb_policy0,*lab_hb_policy1,*lab_hb_policy2,*lab_hb_memory_cell;
void *lab_hb_set_types,*lab_hb_cache;
uintptr_t lab_hb_token;
typedef struct { STBlock base; void *controller; } HBWork;

static struct {
    void *buttons[12],*layout[6],*logger[5],*date[11],*delegate;
    char server,auth,policy[3],check[3],map,system,context,status,publisher,sets[2];
    char center,notification,pool,change;
    unsigned traces,initializers,allocations,checks,common,dates,layouts,loggers;
    unsigned masks[4],lists,delivered,expected,visited,ignored;
    DPList registrations[4],installed,groups[7],rules,snapshot,building,cache;
    HBClient clients[4];
    HBRule preferences[2];
    HBResult loaded[2];
    HBNotify callback;
    void *owner,*watched;
    HBWork worker;
    STBlock main;
    unsigned groups_used,records,logged,summaries,restriction_notes,observed;
    unsigned submitted,workers,enqueued,delivered_main,changes,cache_builds,updates;
} hb;

static void hb_prepare(void) {
    memset(&hb,0,sizeof(hb));
    lab_hb_token=0;
    lab_hb_cache=0;
    lab_hb_set_types=&lab_hb_set_class;
    lab_hb_auth_class=&hb.auth;
    lab_hb_policy0=&hb.policy[0];
    lab_hb_policy1=&hb.policy[1];
    lab_hb_policy2=&hb.policy[2];
    lab_hb_memory_cell=&hb.notification;
}
void *lab_hb_new(void *cls) {
    if(cls==&lab_hb_button_class) return lab_hb_button(hb.buttons);
    if(cls==&lab_hb_logger_class) return lab_hb_logger(hb.logger);
    EV_CHECK(cls==&lab_hb_layout_class);
    return lab_hb_layout(hb.layout);
}
void *lab_hb_super(void **pair,const char *sel) {
    void **obj=pair[0];
    EV_CHECK(sel==lab_kit_init_sel && !obj[0] &&
             ((obj==hb.buttons && pair[1]==&lab_hb_button_class) ||
              (obj==hb.layout && pair[1]==&lab_hb_layout_class)));
    obj[0]=pair[1];
    hb.initializers++;
    return obj;
}
void *lab_hb_alloc(void *cls) {
    if(cls==lab_hb_auth_class && hb.allocations<3) return &hb.check[hb.allocations++];
    if(cls==&lab_hb_list_class && hb.lists<4) return &hb.registrations[hb.lists++];
    if(cls==&lab_hb_map_class) return &hb.map;
    if(cls==&lab_hb_set_class && hb.groups_used<7) return &hb.groups[hb.groups_used++];
    EV_CHECK(cls==&lab_hb_date_class);
    return hb.date;
}
void *lab_hb_server(void *cls) { EV_CHECK(cls==&lab_hb_server_class); return &hb.server; }
// Distinct policy objects only. There are no external clients or privileges.
void *lab_hb_auth(void *obj,void *cmd,void *policy) {
    EV_CHECK(hb.checks<3 && obj==&hb.check[hb.checks] && policy==&hb.policy[hb.checks]);
    hb.checks++;
    return obj;
}
void lab_hb_delegate(void *server,void *cmd,void *delegate) {
    EV_CHECK(server==&hb.server && delegate==hb.buttons && !hb.delegate && hb.checks==3);
    hb.delegate=delegate;
}
void *lab_hb_map_get(void *map,void *cmd,unsigned kind) {
    EV_CHECK((!map || map==&hb.map) && kind>=1 && kind<=4);
    return !bad && map && kind<=hb.lists?&hb.registrations[kind-1]:0;
}
void lab_hb_map_set(void *map,void *cmd,void *value,unsigned kind) {
    EV_CHECK(map==&hb.map && kind==hb.lists && kind>=1 && kind<=4 && value==&hb.registrations[kind-1]);
}
void *lab_hb_mask_for(void *obj,void *cmd,unsigned kind) {
    EV_CHECK(obj==hb.masks && kind==1);
    return &hb.masks[0];
}
unsigned lab_hb_value(unsigned *value) { return *value; }
void *lab_hb_client(HBClient *client) { hb.visited++; return client; }
unsigned lab_hb_priority(HBClient *client) { return client->priority; }
unsigned lab_hb_can(HBClient *client) { return client->enabled; }
unsigned lab_hb_mask(HBClient *client) { return client->mask; }
void *lab_hb_endpoint(HBClient *client) { return &client->endpoint; }
void lab_hb_send_local(void *obj,void *cmd,uintptr_t event,uintptr_t kind,uintptr_t priority,void *endpoint) {
    EV_CHECK(obj==hb.buttons && event==1 && kind==hb.expected && priority==5 && endpoint==&hb.clients[3].endpoint);
    hb.delivered++;
}
static unsigned hb_press(unsigned kind) {
    hb.expected=kind;
    if(kind==1) return lab_hb_press0(hb.buttons,0,5);
    if(kind==2) return lab_hb_press1(hb.buttons,0,5);
    if(kind==3) return lab_hb_press2(hb.buttons,0,5);
    return lab_hb_press3(hb.buttons,0,5);
}
static int hb_buttons(void) {
    REQUIRE(ev_slot(2368)==hb.buttons && hb.delegate==hb.buttons && hb.buttons[1]==&hb.server);
    for(unsigned i=0;i<3;i++) REQUIRE(hb.buttons[2+i]==&hb.check[i]);
    lab_hb_set(hb.buttons,0,st.app);
    REQUIRE(lab_hb_get(hb.buttons)==st.app);
    hb.buttons[7]=hb.masks;
    REQUIRE(!lab_hb_consumers(hb.buttons));
    hb.masks[0]=2;
    REQUIRE(lab_hb_consumers(hb.buttons));
    hb.clients[0]=(HBClient){4,1,2,0};
    hb.clients[1]=(HBClient){6,0,2,0};
    hb.clients[2]=(HBClient){5,1,4,0};
    hb.clients[3]=(HBClient){5,1,2,0};
    for(unsigned kind=1;kind<=4;kind++) {
        REQUIRE(!hb_press(kind) && hb.lists==kind-1);
        DPList *list=lab_hb_map(hb.buttons,0,kind,1);
        REQUIRE(list==&hb.registrations[kind-1] && lab_hb_map(hb.buttons,0,kind,1)==list);
        for(unsigned j=0;j<4;j++) list->items[j]=&hb.clients[j];
        list->count=3;
        REQUIRE(!hb_press(kind) && hb.delivered==kind-1);
        list->count=4;
        REQUIRE(hb_press(kind) && hb.delivered==kind);
    }
    return !bad && hb.visited==28;
}

// Initial inventory from the application library filters. SpringBoard and
// one prior record already exist. The other accepted application is new.
void lab_hb_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    static const unsigned values[]={0x2b840034,0x2b840038,0x2b844f70,0x2b844f74};
    EV_CHECK(hb.traces<4 && values[hb.traces]==code && !(a|b|c|d));
    hb.traces++;
}
void lab_hb_append(DPList *list,void *cmd,void *obj) {
    EV_CHECK(list && list->count<4 && obj);
    if(bad) return;
    for(unsigned i=0;i<list->count;i++) if(list->items[i]==obj) return;
    list->items[list->count++]=obj;
    list->mutation++;
}
DPList *lab_hb_installed(void *library) {
    EV_CHECK(library==&st.library && !hb.installed.count);
    for(unsigned i=0;i<4;i++) if(st.records[i].installed) lab_hb_append(&hb.installed,0,&st.records[i]);
    return &hb.installed;
}
DPList *lab_hb_array(DPList *list,void *cmd,DPList *source) {
    if(source) *list=*source;
    return list;
}
void lab_hb_union(DPList *list,void *cmd,DPList *other) {
    for(unsigned i=0;i<other->count;i++) lab_hb_append(list,0,other->items[i]);
}
void lab_hb_remove(DPList *list,void *cmd,void *record) {
    for(unsigned i=0;i<list->count;i++) if(list->items[i]==record) {
        list->items[i]=list->items[--list->count];
        list->mutation++;
        return;
    }
    EV_CHECK(0);
}
static DPList *hb_list(void *obj) { return obj==st.app[3]?&hb.rules:obj; }
uintptr_t lab_hb_count(void *obj) { return hb_list(obj)->count; }
uintptr_t lab_hb_enum(void *obj,void *cmd,DPCursor *cursor,void **buffer,uintptr_t capacity) {
    DPList *list=hb_list(obj);
    EV_CHECK(capacity==16);
    if(!list || cursor->index>=list->count) return 0;
    cursor->mutation=&list->mutation;
    cursor->batch=buffer;
    *buffer=list->items[cursor->index++];
    return 1;
}
STRecord *lab_hb_existing(void *controller,void *cmd,const char *key) {
    EV_CHECK(controller==st.app);
    STRecord *r=st_record(key);
    return r==&st.records[1]?0:r;
}
void *lab_hb_push(void) { EV_CHECK(!hb.pool); hb.pool=1; return &hb.pool; }
void lab_hb_pop(void *pool) { EV_CHECK(pool==&hb.pool && hb.pool); hb.pool=0; }
HBResult *lab_hb_record(void *controller,void *cmd,STRecord *record,unsigned inform) {
    EV_CHECK(controller==st.app && hb.pool && !inform && hb.records<2 &&
             record==&st.records[hb.records?3:1]);
    if(bad) return 0;
    HBResult *r=&hb.loaded[hb.records++];
    r->record=record;
    r->success=1;
    r->replaced=record==&st.records[3];
    lab_hb_append(&hb.rules,0,(void *)record->identifier);
    hb.preferences[hb.records-1].record=record;
    return r;
}
void *lab_hb_format(void *cls,void *cmd,void *format) {
    EV_CHECK(cls==&lab_hb_string_class && format==&lab_hb_format_string);
    return &hb.change;
}
void lab_hb_step(void *cls,void *cmd,unsigned step,unsigned party,unsigned phase,unsigned ok,
                 const char *key,void *description) {
    EV_CHECK(cls==&lab_hb_transaction_class && step==10+hb.logged && party==10 && phase==3 && ok==1 &&
             st_record(key)==&st.records[hb.logged?3:1] && description==&hb.change);
    hb.logged++;
}
void lab_hb_summary(void *controller,void *cmd,DPList *added,DPList *removed,DPList *replaced,void *updated) {
    EV_CHECK(controller==st.app && !updated && !removed->count && added->count==1 && replaced->count==1 &&
             st_record(added->items[0])==&st.records[1] && st_record(replaced->items[0])==&st.records[3]);
    hb.summaries++;
}
void lab_hb_restrictions(void *controller) {
    EV_CHECK(controller==st.app && hb.summaries==1);
    hb.restriction_notes++;
}

void *lab_hb_center(void) { return &hb.center; }
void lab_hb_watch(void *center,void *owner,HBNotify callback,void *name,void *obj,unsigned mode) {
    EV_CHECK(center==&hb.center && owner==st.app && callback==lab_hb_notify &&
             name==lab_hb_icon && !obj && mode==4 && !hb.callback);
    hb.owner=owner;
    hb.callback=callback;
    hb.watched=name;
}
void *lab_hb_default(void *cls) { EV_CHECK(cls==&lab_hb_center_class); return &hb.notification; }
void lab_hb_memory(void *center,void *cmd,void *app,void *sel,void *name,void *obj) {
    EV_CHECK(center==&hb.notification && app==st.app && sel==lab_hb_warning &&
             name==lab_hb_memory_cell && !obj);
    hb.observed++;
}
static void hb_post(const char *name) {
    if(strcmp(name,hb.watched)) { hb.ignored++; return; }
    hb.callback(&hb.center,hb.owner,hb.watched,0,0);
}
DPList *lab_hb_snapshot(void *dict) {
    EV_CHECK(dict==st.app[3] && hb.submitted==hb.workers);
    hb.snapshot=hb.rules;
    return &hb.snapshot;
}
HBRule *lab_hb_rule(void *dict,void *cmd,const char *key) {
    EV_CHECK(dict==st.app[3] || dict==&hb.snapshot);
    for(unsigned i=0;i<2;i++) if(!strcmp(hb.preferences[i].record->identifier,key)) return &hb.preferences[i];
    EV_CHECK(0);
    return 0;
}
unsigned lab_hb_update(HBRule *rule) {
    EV_CHECK(hb.workers==hb.submitted && !lab_lang_pending());
    unsigned changed=rule->visible!=rule->wanted;
    rule->visible=rule->wanted;
    hb.updates++;
    return changed;
}
unsigned lab_hb_visible(HBRule *rule) { return rule->visible; }
DPList *lab_hb_capacity(void *cls,void *cmd,uintptr_t capacity) {
    EV_CHECK(cls==&lab_hb_set_class && capacity==2);
    hb.building.count=0;
    hb.cache_builds++;
    return &hb.building;
}
DPList *lab_hb_copy(DPList *list) {
    EV_CHECK(list==&hb.building);
    hb.cache=*list;
    return &hb.cache;
}
// Copy stack captures field by field so arm64e re-signs the invoke pointer.
void lab_hb_enqueue(void *queue,STBlock *block) {
    EV_CHECK(block->descriptor==&lab_hb_descriptor && queue);
    if(block->invoke==lab_hb_work) {
        EV_CHECK(block->owner==&hb.snapshot && hb.submitted==hb.workers && queue!=lab_lang_main);
        hb.worker.base.invoke=block->invoke;
        hb.worker.base.owner=block->owner;
        hb.worker.controller=((HBWork *)block)->controller;
        EV_CHECK(hb.worker.controller==st.app);
        hb.submitted++;
    } else {
        EV_CHECK(block->invoke==lab_hb_deliver && block->owner==st.app && queue==lab_lang_main &&
                 hb.enqueued==hb.delivered_main);
        hb.main.invoke=block->invoke;
        hb.main.owner=block->owner;
        hb.enqueued++;
    }
    if(!bad) lab_hb_schedule(queue);
}
void lab_hb_run_worker(void) {
    hb.workers++;
    hb.worker.base.invoke(&hb.worker.base,0);
}
void lab_hb_run_main(void) {
    EV_CHECK(hb.enqueued==hb.delivered_main+1);
    hb.main.invoke(&hb.main,0);
    hb.delivered_main++;
}
void lab_hb_clear(void *old) { EV_CHECK(old==&hb.cache && lab_lang_running() && !st.app[4]); }
void lab_hb_changed(void *restriction) {
    EV_CHECK(lab_lang_running() && restriction==st.restriction && !st.app[4]);
    hb.changes++;
}
static int hb_visibility(void) {
    REQUIRE(hb.watched && hb.callback && hb.observed==1 && !lab_lang_pending());
    HBRule *a=&hb.preferences[0],*b=&hb.preferences[1];
    a->visible=a->wanted=1;
    DPList *cache=lab_hb_hidden(st.app);
    REQUIRE(cache==&hb.cache && cache->count==1 && cache->items[0]==b->record->identifier);
    hb_post("lab.unrelated");
    REQUIRE(!hb.submitted && hb.ignored==1);
    for(unsigned i=0;i<3;i++) {
        if(i==1) { a->wanted=0; b->wanted=1; }
        if(i==2) a->wanted=1;
        hb_post(lab_hb_icon);
        REQUIRE(!bad && hb.submitted==i+1 && hb.workers==i && !lab_lang_pending());
        lab_hb_drain();
        REQUIRE(!bad && hb.workers==i+1 && hb.updates==2*(i+1) && hb.enqueued==i);
        REQUIRE(lab_hb_hidden(st.app)==cache && lab_lang_pending()==(i!=0));
        REQUIRE(cache->count==1 && cache->items[0]==(i==2?a:b)->record->identifier);
        if(i) {
            lab_lang_pump();
            REQUIRE(!st.app[4] && !lab_lang_pending() && hb.changes==i);
            cache=lab_hb_hidden(st.app);
        }
        REQUIRE(hb.cache_builds==i+1 && cache->count==(i==2?0:1));
    }
    return !bad && hb.delivered_main==2;
}

void lab_hb_common_begin(void) { EV_CHECK(hb.traces==3); hb.common++; }
void *lab_hb_current(void *cls) { EV_CHECK(cls==&lab_hb_process_class); return &hb.system; }
void *lab_hb_last(void *obj) { EV_CHECK(obj==&hb.system); return (ca.pass&1)?0:&hb.context; }
unsigned lab_hb_type(void *context) {
    EV_CHECK(context==((ca.pass&1)?0:&hb.context));
    return context!=0;
}
void *lab_hb_status(void *obj) { EV_CHECK(obj==&hb.context); return &hb.status; }
unsigned lab_hb_signal(void *status) { EV_CHECK(status==&hb.status); return 0; }
void lab_hb_once(uintptr_t *token,void *body) {
    EV_CHECK(token==&lab_hb_token && !*token && body);
    lab_hb_make_date();
    *token=UINTPTR_MAX;
}
void lab_hb_publish(void *obj,void *old) {
    EV_CHECK(obj==hb.date && obj==lab_hb_cache && !old);
    hb.dates++;
}
unsigned lab_hb_logging(void *feature) {
    EV_CHECK(feature==&lab_hb_feature);
    hb.loggers++;
    return 0;
}
unsigned lab_hb_demo(void *cls) { EV_CHECK(cls==&lab_hb_ui_class); return 0; }
void *lab_hb_set_new(void *cls) {
    EV_CHECK(cls==&lab_hb_set_class && hb.layouts<2);
    return bad?0:&hb.sets[hb.layouts++];
}
void *lab_hb_publisher(void *cls) { EV_CHECK(cls==&lab_hb_publisher_class); return &hb.publisher; }

static int hb_finish(void) {
    REQUIRE(!bad && hb.traces==4 && hb.common==1 && hb.dates==1 && hb.initializers==2);
    REQUIRE(lab_hb_date(&lab_hb_date_class)==hb.date && hb.dates==1 && hb.loggers==1 && !ev_slot(1488));
    REQUIRE(ev_slot(2376)==hb.layout && hb.layout[1]==&hb.sets[0] && hb.layout[2]==&hb.sets[1] &&
            hb.layout[3]==&hb.publisher && hb.layouts==2);
    REQUIRE(hb.installed.count==3 && hb.records==2 && hb.logged==2 && hb.groups_used==7 &&
            hb.summaries==1 && hb.restriction_notes==1 && !hb.pool);
    REQUIRE(hb_buttons());
    REQUIRE(hb_visibility());
    return !bad;
}
static void hb_report(void) {
    say("LIBKERNEL SB buttons 4 delegates, 16 kinds tested, 16 delivered, 16 empty, 16 unmatched\n");
    say("LIBKERNEL SB installed 4 added, 4 replaced, 4 system exclusions, 4 change summaries\n");
    say("LIBKERNEL SB visibility 12 workers, 4 unchanged, 8 main deliveries, 4 unrelated ignored\n");
    say("LIBKERNEL SB common 2 empty exits, 2 normal exits, 4 date caches, 4 layout coordinators\n");
}
