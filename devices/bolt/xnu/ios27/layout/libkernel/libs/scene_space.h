// One guest root scene. Its record and settings live until ws_close.
// UIKit installs the coordinate space in the scene and reads back its bounds.
typedef struct {
    const void *isa;
    WSRect *settings;
    WSScene *weak;
} CASpace;
_Static_assert(sizeof(CASpace)==24 && offsetof(CASpace,weak)==16,"UIKit space layout");
const char lab_ca_space_class[]="_UIWindowSceneCoordinateSpace";
const char *lab_ca_space_ref;
const char lab_ca_init_name[]="init";
const int lab_ca_space_offset=312,lab_ca_parent_offset=168,lab_ca_override_offset=152,
          lab_ca_record_offset=56;
static struct {
    CASpace space;
    WSRect settings;
    unsigned parents,records,reads;
} coords;
extern WSRect lab_ca_space_bounds(CASpace *);

static void ca_root_scene(WSScene *scene) {
    EV_CHECK(!coords.space.weak && !scene->fields[6]);
    lab_ca_space_ref=lab_ca_space_class;
    coords=(typeof(coords)){0};
    scene->fields[6]=&ws.definition;
}
CASpace *lab_ca_space_alloc(const void *cls) {
    EV_CHECK(cls==lab_ca_space_class && ca.metrics.scene==&ws.scene && !coords.space.isa);
    coords.space.isa=cls;
    return &coords.space;
}
void *lab_ca_load_parent(void **slot) {
    EV_CHECK(slot==&ws.scene.fields[20] && !*slot);
    coords.parents++;
    return *slot;
}
WSRect *lab_ca_record_settings(void *record) {
    EV_CHECK(record==&ws.definition && coords.parents==2 && !coords.records);
    coords.records++;
    // Same simulated panel and server/client orientation supplied to UIKit.
    coords.settings=lab_ca_rotation(&ws.scene)>2 ? (WSRect){0,0,2436,1125} : (WSRect){0,0,1125,2436};
    return &coords.settings;
}
CASpace *lab_ca_space_super(void **pair,const char *selector) {
    EV_CHECK(pair[0]==&coords.space && pair[1]==coords.space.isa &&
             selector==lab_ca_init_name && coords.records==1);
    return pair[0];
}
WSScene *lab_ca_store_scene(WSScene **slot,WSScene *scene) {
    EV_CHECK(slot==&coords.space.weak && !*slot && scene==ca.metrics.scene);
    *slot=scene;
    return scene;
}
void lab_ca_store_settings(WSRect **slot,WSRect *settings) {
    EV_CHECK(slot==&coords.space.settings && !*slot && settings==&coords.settings && coords.space.weak);
    *slot=settings;
}
WSRect lab_ca_settings_bounds(WSRect *settings) {
    EV_CHECK(settings==&coords.settings && coords.space.weak==&ws.scene && !coords.reads);
    coords.reads++;
    return *settings;
}
static int ca_space_ready(WSScene *scene) {
    REQUIRE(scene->fields[38]==&coords.space && coords.space.isa==lab_ca_space_class);
    REQUIRE(coords.space.weak==scene && coords.space.settings==&coords.settings &&
            coords.parents==2 && coords.records==1 && !coords.reads && !bad);
    return 1;
}
static int ca_space_close(void) {
    REQUIRE(coords.reads==1 && coords.space.weak==&ws.scene && coords.space.settings==&coords.settings);
    coords.space.weak=NULL;
    coords.space.settings=NULL;
    ws.scene.fields[38]=NULL;
    return 1;
}
