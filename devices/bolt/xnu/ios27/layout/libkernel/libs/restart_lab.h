// Local endpoints for the deferred migration, workspace and scene-manager methods.
// Objects live for one launch. Neither the keybag nor a live restart service is contacted.
extern unsigned char lab_flag_system,lab_flag_legacy;
extern unsigned lab_rs_locked(void *),lab_rs_initialized(void *),lab_rs_pending(void *);
extern unsigned lab_rs_query(void *,void *,unsigned);
extern void lab_rs_insert(void *,void *,void *),lab_rs_remove(void *,void *,void *);
extern void *lab_rs_transition(void *),*lab_rs_request(void *);
extern const char *lab_rs_active(void *);
extern void lab_rs_each(STBlock *,void *),lab_rs_observe(void *,void *,void *);
extern void lab_rs_predicate(void *,void *);
const int lab_rs_manager_offset=768,lab_rs_scene_offset=1440,lab_rs_face_offset=2040,lab_rs_lock_offset=1528;
char lab_rs_key_class,lab_rs_protection_class,lab_rs_server_class,lab_rs_descriptor;
char lab_rs_source_class,lab_rs_manager_class,lab_rs_scene_class,lab_rs_face_class;
char lab_rs_startup_class,lab_rs_system_class,lab_rs_switcher_class,lab_rs_front_class;
char lab_rs_hash_class,lab_rs_set_class,lab_rs_predicate_class,lab_rs_files_class;
char lab_rs_counted_class,lab_rs_deactivate_class,lab_rs_category,lab_rs_image;
const char lab_rs_launch_images[]="LaunchImages",lab_rs_migration[]="XBMigration";
const char lab_rs_name[]="SpringBoard - SBSceneManager";
void *lab_rs_maps,*lab_rs_caches,*lab_rs_type_a,*lab_rs_type_b,*lab_rs_type_c,*lab_rs_lane;
void **lab_rs_type_b_cell;
void lab_rs_deferred(STBlock *block,void *arg) { EV_CHECK(0); }
void lab_rs_diagnostic(STBlock *block,void *arg) { EV_CHECK(0); }
void (*lab_rs_builder)(void *,void *);

typedef struct {
    STRecord *record;
    unsigned scenes,launch,container;
} RSManifest;
static struct {
    void *manager[10],*source[1],*startup[8],*scene[17],*face[3];
    char key,protection,server,hash,one,files,system,reasons,reason,coordinator,front;
    char weak,strong,maps,caches,sets[6],counted,types[3],type_set,deactivate,lane,diagnostic;
    char switcher,primary,entity,application_scene,handle,identity,group;
    void *observer,*delegate,*scene_delegate,*reason_value;
    unsigned cleaned,registered,updates,enumerated,copies,traces,extensions,hits,probes,legacy;
    unsigned begins,depth,sweeps,predicates,launches,containers,queries,mask;
    unsigned locked,visible,scene_releases,created;
    STBlock deferred;
    RSManifest manifests[3],*focus;
    DPList empty;
} rs;
static void rs_prepare(void) {
    memset(&rs,0,sizeof(rs));
    lab_rs_builder=lab_rs_predicate;
    lab_rs_type_b_cell=&lab_rs_type_b;
    lab_rs_maps=&rs.maps;
    lab_rs_caches=&rs.caches;
    lab_rs_lane=&rs.lane;
    lab_rs_type_a=&rs.types[0];
    lab_rs_type_b=&rs.types[1];
    lab_rs_type_c=&rs.types[2];
    rs.locked=ca.pass<=2;
    rs.visible=!(ca.pass&1);
    for(unsigned i=0;i<3;i++) rs.manifests[i]=(RSManifest){&st.records[i==2?3:i],3,1,1};
}
void *lab_rs_new(void *cls) {
    if(cls==&lab_rs_protection_class) return &rs.protection;
    if(cls==&lab_rs_server_class) return &rs.server;
    if(cls==&lab_rs_hash_class) return &rs.hash;
    if(cls==&lab_rs_source_class) {
        rs.source[0]=cls;
        return rs.source;
    }
    if(cls==&lab_rs_manager_class) return rs.manager;
    if(cls==&lab_rs_startup_class) return rs.startup;
    if(cls==&lab_rs_scene_class) return rs.scene;
    if(cls==&lab_rs_face_class) return rs.face;
    if(cls==lab_rs_caches && rs.copies<6) return &rs.sets[rs.copies++];
    if(cls==&lab_rs_counted_class) return &rs.counted;
    EV_CHECK(cls==&lab_rs_deactivate_class);
    return &rs.deactivate;
}
void *lab_rs_super(void **pair,const char *sel) {
    void **obj=pair[0];
    EV_CHECK(sel==lab_kit_init_sel && !obj[0] &&
            ((obj==rs.manager && pair[1]==&lab_rs_manager_class) ||
             (obj==rs.scene && pair[1]==&lab_rs_scene_class) ||
             (obj==rs.face && pair[1]==&lab_rs_face_class)));
    obj[0]=pair[1];
    return obj;
}

// The first-unlock registration remains pending. Copy the capture before the frame returns.
void *lab_rs_key(void *cls) { EV_CHECK(cls==&lab_rs_key_class); return &rs.key; }
void lab_rs_wait(void *key,void *cmd,STBlock *block) {
    EV_CHECK(key==&rs.key && block->invoke==lab_rs_deferred && block->owner==st.app &&
             block->descriptor==&lab_rs_descriptor && !rs.registered);
    rs.deferred.owner=block->owner;
    rs.deferred.invoke=block->invoke;
    rs.registered++;
}
void lab_rs_destroy(void **slot) {
    if(*slot==rs.scene) rs.scene_releases++;
    else { EV_CHECK(*slot==st.app); rs.cleaned++; }
    *slot=0;
}
unsigned lab_rs_contains(void *table,void *cmd,void *obj) {
    EV_CHECK(obj==&rs.server && table==st.restriction[3]);
    return table && rs.observer==obj;
}
void *lab_rs_table(void *obj,void *cmd,unsigned opts,unsigned capacity) {
    EV_CHECK(obj==&rs.hash && opts==517 && capacity==16);
    return obj;
}
void lab_rs_add_observer(void *table,void *cmd,void *obj) {
    EV_CHECK(table==&rs.hash && obj==&rs.server && !rs.observer);
    rs.observer=obj;
}
void *lab_rs_single(void *cls,void *cmd,void *obj) {
    EV_CHECK(cls==&lab_rs_set_class && obj==rs.observer);
    return &rs.one;
}
void lab_rs_initial(void *obj,void *set) {
    EV_CHECK(obj==st.restriction && set==&rs.one);
    rs.updates++;
}

// Three installed records represent system, ordinary and internal applications.
// The collection is the same one loaded by the application controller.
void *lab_rs_begin(void *image,const char *name,void *category,unsigned level) {
    EV_CHECK(image==&lab_rs_image && name==lab_rs_migration && category==&lab_rs_category &&
             level==(rs.depth?2:0) && rs.depth<2);
    rs.begins++;
    return &rs.depth;
}
void lab_rs_start(void *token,uintptr_t *scope) {
    EV_CHECK(token==&rs.depth && !scope[0] && !scope[1]);
    scope[0]=++rs.depth;
}
void lab_rs_end(uintptr_t *scope) { EV_CHECK(scope[0]==rs.depth && rs.depth); rs.depth--; }
DPList *lab_rs_values(void *dict) {
    EV_CHECK(dict==&st.dict[0] && st.locked && hb.summaries==1 && hb.installed.count==3);
    rs.sweeps++;
    return &hb.installed;
}
unsigned lab_rs_is_system(STRecord *obj) { return obj==&st.records[0]; }
unsigned lab_rs_internal(STRecord *obj) { return obj==&st.records[3]; }
RSManifest *lab_rs_manifest(STRecord *obj) {
    EV_CHECK(rs.depth==2 && obj->installed);
    for(unsigned i=0;i<3;i++) if(rs.manifests[i].record==obj) return rs.focus=&rs.manifests[i];
    EV_CHECK(0);
    return 0;
}
void lab_rs_mask(unsigned *filter,void *cmd,unsigned mask) {
    EV_CHECK(filter==&rs.mask && (mask==1 || mask==2));
    *filter=mask;
}
void lab_rs_delete(RSManifest *manifest,void *cmd,void *builder) {
    EV_CHECK(manifest==rs.focus && builder==&lab_rs_builder && manifest->scenes==3);
    rs.mask=0;
    lab_rs_builder(builder,&rs.mask);
    EV_CHECK(rs.mask==1);
    if(rs.mask==1) manifest->scenes=0;
    rs.predicates++;
}
void *lab_rs_files(void *cls) { EV_CHECK(cls==&lab_rs_files_class); return &rs.files; }
void *lab_rs_container(RSManifest *manifest) { EV_CHECK(manifest==rs.focus); return &manifest->container; }
void *lab_rs_info(void *obj) { EV_CHECK(obj==rs.focus->record); return obj; }
void *lab_rs_root(void *obj) { EV_CHECK(obj==rs.focus->record); return rs.focus; }
void *lab_rs_append(RSManifest *root,void *cmd,const char *component) {
    EV_CHECK(root==rs.focus && !strcmp(component,"LaunchImages"));
    return &root->launch;
}
unsigned lab_rs_remove_path(void *manager,void *cmd,unsigned *item,void *error) {
    EV_CHECK(manager==&rs.files && !error && (item==&rs.focus->launch || item==&rs.focus->container));
    if(bad) return 0;
    EV_CHECK(*item==1);
    if(item==&rs.focus->launch) rs.launches++;
    else {
        EV_CHECK(!rs.focus->launch);
        rs.focus->scenes=0;
        rs.containers++;
    }
    *item=0;
    return 1;
}
void *lab_rs_filter(void *cls) { EV_CHECK(cls==&lab_rs_predicate_class); rs.mask=0; return &rs.mask; }
void *lab_rs_group(void *obj) { EV_CHECK(obj==rs.focus); return &rs.group; }
void *lab_rs_matching(void *obj,void *cmd,void *group,unsigned *filter) {
    EV_CHECK(obj==rs.focus && group==&rs.group && filter==&rs.mask && *filter==2 && !rs.focus->launch);
    rs.queries++;
    return &rs.empty;
}
uintptr_t lab_rs_count(void *obj) {
    if(obj==&rs.reasons) return !!rs.reason_value;
    EV_CHECK(obj==&rs.empty);
    return rs.empty.count;
}

// Workspace queries are independent of actual restart or shutdown facilities.
void *lab_rs_service(void *cls) { EV_CHECK(cls==&lab_rs_system_class); return &rs.system; }
void *lab_rs_reasons(void *cls) { EV_CHECK(cls==&lab_rs_set_class); return &rs.reasons; }
void lab_rs_add_reason(void *obj,void *cmd,void *reason) {
    EV_CHECK(obj==&rs.reasons && reason==&rs.reason);
    rs.reason_value=reason;
}
void lab_rs_drop_reason(void *obj,void *cmd,void *reason) {
    EV_CHECK(obj==&rs.reasons && reason==rs.reason_value);
    rs.reason_value=0;
}
unsigned lab_rs_locked_scenes(void *obj) { EV_CHECK(obj==&rs.coordinator); return rs.locked; }
void *lab_rs_switcher(void *cls) { EV_CHECK(cls==&lab_rs_switcher_class); return &rs.switcher; }
void *lab_rs_primary(void *obj) { EV_CHECK(obj==&rs.switcher); return rs.visible?&rs.primary:0; }
void *lab_rs_entity(void *obj) { EV_CHECK(!obj || obj==&rs.primary); return obj?&rs.entity:0; }
void *lab_rs_application_scene(void *obj) { EV_CHECK(!obj || obj==&rs.entity); return obj?&rs.application_scene:0; }
void *lab_rs_scene_handle(void *obj) { EV_CHECK(!obj || obj==&rs.application_scene); return obj?&rs.handle:0; }
STRecord *lab_rs_application(void *obj) { EV_CHECK(!obj || obj==&rs.handle); return obj?&st.records[1]:0; }
const char *lab_rs_identifier(STRecord *obj) { EV_CHECK(!obj || obj==&st.records[1]); return obj?obj->identifier:0; }

void lab_rs_trace(unsigned code,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    EV_CHECK(code==0x2b845118 && !(a|b|c|d) && rs.traces<2);
    rs.traces++;
}
void *lab_rs_weak(void **slot,void *value) {
    EV_CHECK(value==rs.scene || value==lab_ev_app);
    return *slot=value;
}
void lab_rs_copy(void **slot,void **src) { lab_rs_weak(slot,*src); }
void *lab_rs_front(void *cls) { EV_CHECK(cls==&lab_rs_front_class); return &rs.front; }
void lab_rs_delegate(void *obj,void *cmd,void *delegate) {
    EV_CHECK(obj==&rs.front && delegate==rs.scene && !rs.delegate);
    rs.delegate=delegate;
}
void *lab_rs_weak_map(void *cls) { EV_CHECK(cls==lab_rs_maps); return &rs.weak; }
void *lab_rs_strong_map(void *cls) { EV_CHECK(cls==lab_rs_maps); return &rs.strong; }
void *lab_rs_types(void *cls,void *cmd,void *first) {
    EV_CHECK(cls==&lab_rs_set_class && first==lab_rs_type_a);
    return &rs.type_set;
}
void *lab_rs_diagnostics(unsigned kind,const char *name,void *lane,STBlock *block) {
    EV_CHECK(kind==2 && name==lab_rs_name && lane==lab_rs_lane && block->owner==rs.scene &&
             block->invoke==lab_rs_diagnostic && block->descriptor==&lab_rs_descriptor);
    return &rs.diagnostic;
}
void lab_rs_enumerate(void *obj,void *cmd,STBlock *block) {
    EV_CHECK(obj==&rs.front && rs.delegate==rs.scene && block->owner==rs.scene &&
             block->invoke==lab_rs_each && block->descriptor==&lab_rs_descriptor);
    if(!bad) block->invoke(block,&ws.scene);
    rs.enumerated++;
}
void lab_rs_attach(void *obj,void *cmd,void *delegate) {
    EV_CHECK(obj==&ws.scene && delegate==rs.scene && !rs.scene_delegate);
    rs.scene_delegate=delegate;
}
void lab_rs_extensions(void *obj,void *cmd,void *scene) {
    EV_CHECK(obj==rs.scene_delegate && scene==&ws.scene);
    rs.extensions++;
}
void *lab_rs_definition(void *scene) { EV_CHECK(scene==&ws.scene); return &ws.definition; }
void *lab_rs_identity(void *def) { EV_CHECK(def==&ws.definition); return &rs.identity; }
void *lab_rs_get(void *map,void *cmd,void *key) {
    EV_CHECK(key==&rs.identity && map==(rs.probes?&rs.weak:&rs.strong));
    rs.probes++;
    if((map==&rs.strong && rs.visible) || (map==&rs.weak && ca.pass==3)) {
        rs.hits++;
        return &rs.handle;
    }
    return 0;
}
void lab_rs_created(void *handle,void *cmd,void *scene) {
    EV_CHECK(handle==&rs.handle && scene==&ws.scene && rs.hits==1);
    rs.created++;
}
unsigned lab_rs_is_legacy(void *scene) { EV_CHECK(scene==&ws.scene); return ca.pass==1; }
void lab_rs_legacy_scene(void *obj,void *cmd,void *scene) {
    EV_CHECK(obj==rs.scene && scene==&ws.scene && !rs.hits);
    rs.legacy++;
}

static int rs_finish(void) {
    unsigned system=ca.pass>=3,legacy=ca.pass==3;
    REQUIRE(!bad && lab_flag_system==system && lab_flag_legacy==legacy);
    REQUIRE(!rs.depth && rs.sweeps==system+legacy && rs.begins==3*system+4*legacy);
    REQUIRE(rs.predicates==2*system && rs.launches==3*legacy && rs.containers==3*legacy && rs.queries==2*legacy);
    for(unsigned i=0;i<3;i++) {
        RSManifest *m=&rs.manifests[i];
        REQUIRE(m->scenes==((legacy || (system && i!=1))?0:3) && m->launch==!legacy && m->container==!legacy);
    }
    REQUIRE(rs.registered==1 && rs.deferred.owner==st.app && rs.deferred.invoke==lab_rs_deferred);
    REQUIRE(rs.cleaned==3 && st.app[10]==&rs.protection && st.app[14]==&rs.server);
    lab_rs_observe(st.restriction,0,&rs.server);
    REQUIRE(rs.observer==&rs.server && rs.updates==1 && st.restriction[3]==&rs.hash);
    REQUIRE(rs.traces==2 && ev_slot(768)==rs.manager && rs.manager[1]==lab_ev_app &&
            rs.manager[3]==rs.startup && rs.manager[5]==rs.source && rs.manager[7]==&rs.reasons &&
            rs.manager[8]==&rs.system && rs.source[0]==&lab_rs_source_class);
    REQUIRE(!lab_rs_initialized(rs.manager) && !lab_rs_request(rs.manager) && !lab_rs_transition(rs.manager));
    REQUIRE(!lab_rs_pending(rs.manager));
    lab_rs_insert(rs.manager,0,&rs.reason);
    REQUIRE(lab_rs_pending(rs.manager) && !lab_rs_query(rs.manager,0,0));
    lab_rs_remove(rs.manager,0,&rs.reason);
    REQUIRE(!lab_rs_pending(rs.manager) && !rs.reason_value);
    REQUIRE(!ev_slot(1528));
    ev_assign(1528,&rs.coordinator);
    REQUIRE(lab_rs_locked(rs.manager[5])==rs.locked);
    ev_assign(1528,0);
    REQUIRE(lab_rs_active(rs.manager[5])==(rs.visible?st.records[1].identifier:0));
    REQUIRE(ev_slot(1440)==rs.scene && rs.scene[1]==&rs.front && rs.scene[2]==&rs.strong &&
            rs.scene[3]==&rs.weak && rs.scene[16]==st.app && rs.scene[15]==&rs.diagnostic);
    REQUIRE(rs.copies==6 && rs.scene[10]==&rs.counted && rs.scene[11]==&rs.deactivate && rs.scene[13]==&rs.type_set);
    REQUIRE(rs.scene_releases==2 && rs.enumerated==1 && rs.extensions==1 && rs.probes==2-rs.visible);
    REQUIRE(rs.hits==(ca.pass!=1) && rs.created==rs.hits && rs.legacy==(ca.pass==1));
    REQUIRE(ev_slot(2040)==rs.face && rs.face[1]==rs.scene);
    return !bad;
}
static void rs_report(void) {
    say("LIBKERNEL SB deferred 2 system sweeps, 4 scene predicates, 1 legacy sweep, 3 launch directories\n");
    say("LIBKERNEL SB controller returned 4, 4 deferred callbacks, 4 restriction observers, 12 weak releases\n");
    say("LIBKERNEL SB restart 4 managers, 4 pending reasons added and removed, 4 idle transitions\n");
    say("LIBKERNEL SB workspace queries 2 locked, 2 unlocked, 2 primary identifiers, 2 empty\n");
    say("LIBKERNEL SB scene managers 4 delegates, 2 strong hits, 1 weak hit, 1 miss, 4 face managers\n");
}
