// Isolated receiver storage for the relocated loadView path. The Objective-C
// allocator's metadata-only classes stay metadata-only. This is not a live
// application controller. Only SpringBoard's loadView requests the view.
typedef struct { ClassRecord *isa; void *slot[150]; } RootController;
typedef struct { ClassRecord *isa; void *slot[54]; } RootView;
typedef struct { void *isa; WSRect frame; char rest[416]; } RootChild;
_Static_assert(sizeof(RootController)==1208 && sizeof(RootView)==440 &&
               sizeof(RootChild)==456,"Root layout");
void *lab_root_class,*lab_root_child_class,*lab_root_group_class;
const char lab_root_init_sel[]="initWithFrame:",lab_root_layout_sel[]="layoutSubviews";
const int lab_root_uses_offset=416,lab_root_child_offset=424,lab_root_icon_offset=432,
          lab_root_existing_offset=24,lab_root_layer_offset=176;
static const WSRect zero_frame;
const WSRect *lab_root_zero;
static struct {
    RootController controller;
    RootView view;
    RootChild child;
    char child_class,group_class,group;
    WSWindow *window;
    void *layer;
    unsigned refs,attached,layouts,frames;
    bool group_live,super_init;
} root;
extern void lab_ca_root_load(RootController *),lab_ca_root_layout(RootView *);
extern RootView *lab_ca_root_if_loaded(RootController *);
extern RootChild *lab_ca_root_child(RootView *);
extern void *lab_ca_root_layer(RootView *);
extern unsigned lab_ca_root_uses(RootView *);
extern int lab_root_draw(void *,unsigned);
extern void *lab_root_layer_open(ClassRecord *);

static int root_method(ClassRecord *cls,const char *sel,const char *owner) {
    LabMethod m;
    return lab_table_find(lab_proxy_key(cls),sel,&m) && !strcmp(m.owner,owner) &&
           !strcmp(m.source,"/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard");
}
RootView *lab_root_alloc(ClassRecord *cls) {
    EV_CHECK(cls==lab_root_class && !root.refs && !root.view.isa);
    root.view.isa=cls;
    root.refs=1;
    return &root.view;
}
RootView *lab_root_super(void **pair,const char *sel,WSRect frame) {
    EV_CHECK(pair[0]==&root.view && pair[1]==lab_root_class && sel==lab_root_init_sel &&
             !root.super_init && !frame.x && !frame.y && !frame.width && !frame.height);
    root.super_init=true;
    root.view.slot[21]=root.layer;
    return pair[0];
}
RootChild *lab_root_new_child(void *cls) {
    EV_CHECK(cls==lab_root_child_class && root.super_init && !root.child.isa);
    root.child.isa=cls;
    return &root.child;
}
void lab_root_add(RootView *view,void *cmd,RootChild *child) {
    (void)cmd;
    EV_CHECK(view==&root.view && child==&root.child && child==lab_ca_root_child(view) && !root.attached);
    root.attached++;
}
void *lab_root_new_group(void *cls) {
    EV_CHECK(cls==lab_root_group_class && !root.group_live && root.attached==1);
    root.group_live=true;
    return &root.group;
}
void lab_root_background(void *icon,void *cmd,void *group) {
    (void)cmd;
    // loadView precedes icon installation. Messaging the nil icon has no effect.
    EV_CHECK(!icon && group==&root.group && root.group_live);
}
void lab_root_set(RootController *controller,void *cmd,RootView *view) {
    (void)cmd;
    EV_CHECK(controller==&root.controller && !controller->slot[2] && view==&root.view &&
             root.refs==1 && root.attached==1 && !root.group_live && lab_ca_root_uses(view)==1);
    controller->slot[2]=view;
    root.refs++;
}
void lab_root_release(void *obj) {
    if(obj==&root.group) {
        EV_CHECK(root.group_live);
        root.group_live=false;
    } else {
        EV_CHECK(obj==&root.view && root.refs);
        root.refs--;
    }
}
void lab_root_super_layout(void **pair,const char *sel) {
    EV_CHECK(pair[0]==&root.view && pair[1]==lab_root_class && sel==lab_root_layout_sel &&
             root.window==ws.key && root.refs==1 && root.frames==root.layouts);
    root.layouts++;
}
void lab_root_child_frame(RootChild *child,void *cmd,WSRect frame) {
    (void)cmd;
    EV_CHECK(child==&root.child && root.layouts==root.frames+1 && root.attached==1);
    child->frame=frame;
    root.frames++;
}
static int root_probe(void) {
    REQUIRE(ws.key==&ws.window && ws.key->scene==&ws.scene && ws.shown && ws.binder.holder==&ws.scene);
    REQUIRE(!root.window && !root.refs);
    root=(typeof(root)){.window=ws.key};
    root.controller.isa=lab_proxy_class("SBHomeScreenViewController");
    lab_root_class=lab_proxy_class("SBHomeScreenView");
    lab_root_child_class=&root.child_class;
    lab_root_group_class=&root.group_class;
    lab_root_zero=&zero_frame;
    REQUIRE(root.controller.isa && lab_root_class && class_getInstanceSize(root.controller.isa)==sizeof(root.controller)
            && class_getInstanceSize(lab_root_class)==sizeof(root.view));
    REQUIRE(root_method(root.controller.isa,"loadView","SBHomeScreenViewController") &&
            root_method(lab_root_class,"initWithFrame:","SBHomeScreenView") &&
            root_method(lab_root_class,"layoutSubviews","SBHomeScreenView"));
    root.layer=lab_root_layer_open(lab_proxy_class("CALayer"));
    REQUIRE(root.layer && !lab_ca_root_if_loaded(&root.controller));
    lab_ca_root_load(&root.controller);
    RootView *owned=lab_ca_root_if_loaded(&root.controller);
    REQUIRE(!bad && owned==&root.view && root.refs==1 && object_getClass(owned)==lab_root_class);
    REQUIRE(lab_ca_root_layer(owned)==root.layer && lab_ca_root_child(owned)==&root.child);
    say("WINDOW root SBHomeScreenViewController.loadView -> SBHomeScreenView -> layer\n");
    REQUIRE(lab_root_draw(lab_ca_root_layer(owned),375));
    REQUIRE(lab_root_draw(lab_ca_root_layer(owned),750));
    REQUIRE(root.layouts==2 && root.frames==2 && !bad && root.refs==1);
    root.controller.slot[2]=NULL;
    lab_root_release(owned);
    root.window=NULL;
    return !bad && !root.refs && !lab_ca_root_if_loaded(&root.controller);
}
// The display code receives only the frame produced by the original layoutSubviews.
int lab_root_layout_frame(void *layer,double *rect) {
    RootView *view=lab_ca_root_if_loaded(&root.controller);
    REQUIRE(view && lab_ca_root_layer(view)==layer && root.window==ws.key);
    lab_ca_root_layout(view);
    RootChild *child=lab_ca_root_child(view);
    REQUIRE(!bad && child==&root.child && root.frames==root.layouts);
    memcpy(rect,&child->frame,sizeof(child->frame));
    return 1;
}
