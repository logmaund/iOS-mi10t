// Included by restore_lab.h. The guest has one mounted scratch tree per pass.
// Keep the wallpaper Library separate from the earlier identifier fixtures.
const char lab_wall_name0[]="LockBackground.jpg",lab_wall_name1[]="HomeBackground.jpg",
           lab_wall_name2[]="LockBackgroundPortrait.jpg",lab_wall_name3[]="HomeBackgroundLandscape.jpg",
           lab_wall_name4[]="LockBackgroundThumbnail.jpg",lab_wall_name5[]="HomeBackgroundThumbnail.jpg";
const char lab_sb_folder[]="SpringBoard",lab_pt_name[]="com.apple.PrototypeTools";
static const char near_name[]="HomeBackground.jpg.bak";
static Item sb_dir,wall_src,wall_dst,wall_disk;
static List wall_names,wall_listing;
static char wall_buffer[entries][64];
static unsigned wall_scans,wall_matches,attempts,moved,missing_src,stale,attempt_mask,remove_mask;
static unsigned disk_removed,wall_resets,wall_clears,notifications;
static unsigned wall_store[3];

// Initialize the table at runtime. A static pointer table requires dyld rebases.
static const char *wall_files[6];
static const char *filename(unsigned i) { return i<6?wall_files[i]:NULL; }
static unsigned source_set(void) { return pass==0?0:pass==3?33:63; }
static unsigned stale_set(void) { return pass==2?31:pass==3?3:1; }
static int wall_file(const char *dir,const char *name,unsigned tag,int create) {
    char full[capacity];
    if(!component(full,dir,name)) return 0;
    if(!tag) return absent(full);
    unsigned char data[2]={(unsigned char)tag,0};
    long fd=syscall6(SYS_open,(long)full,create?O_WRONLY|0x200|0x800:0,0600,0,0,0);
    if(fd<0) return 0;
    long n=create?syscall6(SYS_write,fd,(long)data,1,0,0,0):
                  syscall6(SYS_read,fd,(long)data,2,0,0,0);
    return !syscall6(SYS_close,fd,0,0,0,0,0) && n==1 && data[0]==tag;
}
static struct { unsigned refs,clear,active,enabled,archives; } proto;
static int seed_wallpaper(void) {
    char base[capacity],dir[capacity];
    CHECK(component(base,roots[0].value,"System"));
    CHECK(component(dir,base,"Fixture") && make_dir(dir));
    CHECK(component(wall_library.value,dir,"Library") && make_dir(wall_library.value));
    CHECK(component(wall_disk.value,dir,"Wallpaper") && make_dir(wall_disk.value));
    CHECK(marker(wall_disk.value,leaf,1));
    for(unsigned i=0;i<3;i++) wall_store[i]=i+1;
    CHECK(component(sb_dir.value,wall_library.value,lab_sb_folder) && make_dir(sb_dir.value));
    for(unsigned i=0;i<6;i++) {
        if(source_set()&(1u<<i)) CHECK(wall_file(wall_library.value,filename(i),i+1,1));
        if(stale_set()&(1u<<i)) CHECK(wall_file(sb_dir.value,filename(i),i+11,1));
    }
    CHECK(wall_file(wall_library.value,near_name,77,1) && wall_file(sb_dir.value,near_name,88,1));
    // A negative scan must request a second batch.
    for(unsigned i=0;i<15;i++) {
        char other[]="keep-A";
        other[5]+=(char)i;
        CHECK(wall_file(wall_library.value,other,i+31,1));
    }
    proto.clear=proto.archives=0;
    proto.active=proto.enabled=1;
    attempt_mask=remove_mask=0;
    return 1;
}
List *lab_names_alloc(void *cls) {
    if(cls!=lab_array_class || wall_names.refs || pass==1) record_error(__LINE__);
    wall_names.refs=1;
    return &wall_names;
}
List *lab_names_init(List *o,uintptr_t cmd,const char *first,...) {
    __builtin_va_list args;
    __builtin_va_start(args,first);
    o->items[0]=first;
    for(unsigned i=1;i<6;i++) o->items[i]=__builtin_va_arg(args,const char *);
    const char *end=__builtin_va_arg(args,const char *);
    __builtin_va_end(args);
    if(o!=&wall_names || end) record_error(__LINE__);
    o->count=6;
    for(unsigned i=0;i<6;i++) if(o->items[i]!=filename(i)) record_error(__LINE__);
    return o;
}
List *lab_wall_list_hold(List *o) {
    if(o!=&wall_names && o!=&wall_listing) { record_error(__LINE__); return NULL; }
    o->refs++;
    return o;
}
void lab_wall_list_drop(List *o) {
    if((o!=&wall_names && o!=&wall_listing) || !o->refs) record_error(__LINE__);
    else o->refs--;
}
List *lab_wall_read(void *obj,Item *dir,void *err) {
    if(obj!=&bridge || err || dir->refs!=1 || wall_listing.refs ||
       !enumerate_files(dir->value,&wall_listing,wall_buffer)) { record_error(__LINE__); return NULL; }
    wall_scans++;
    return &wall_listing;
}
unsigned lab_wall_contains(List *o,uintptr_t cmd,const char *name) {
    if(o!=&wall_names || o->refs!=1 || wall_listing.refs!=1) record_error(__LINE__);
    for(unsigned i=0;i<o->count;i++) if(!strcmp(o->items[i],name)) {
        wall_matches++;
        return 1;
    }
    return 0;
}
static int wall_index(Item *o,const char *base) {
    char exact[capacity];
    for(unsigned i=0;i<6;i++)
        if(component(exact,base,filename(i)) && !strcmp(o->value,exact)) return (int)i;
    return -1;
}
Item *lab_wall_path(Item *dir,uintptr_t cmd,const char *name) {
    if(dir==&wall_library && name==lab_sb_folder) return &sb_dir;
    Item *out=dir==&sb_dir?&wall_dst:&wall_src;
    if((dir!=&wall_library && dir!=&sb_dir) || dir->refs!=1 || out->refs ||
       !component(out->value,dir->value,name) || wall_index(out,dir->value)<0)
        record_error(__LINE__);
    return out;
}
int lab_wall_target(Item *o) { return o==&wall_dst || o==&wall_disk; }
unsigned lab_wall_remove(void *obj,Item *item,void *err) {
    if(obj!=&bridge || err || pass==1) { record_error(__LINE__); return 0; }
    if(item==&wall_disk) {
        if(!lab_lang_running() || pass==2 || disk_removed || !delete_marker_dir(item->value))
            { record_error(__LINE__); return 0; }
        disk_removed=1;
        return 1;
    }
    int i=wall_index(item,sb_dir.value);
    if(item!=&wall_dst || item->refs!=1 || i<0 || pass<2 || (remove_mask&(1u<<i)))
        { record_error(__LINE__); return 0; }
    remove_mask|=1u<<i;
    long rc=syscall6(10,(long)item->value,0,0,0,0,0);
    if(rc!=((stale_set()&(1u<<i))?0:-2)) record_error(__LINE__);
    if(!rc) stale++;
    return !rc;
}
unsigned lab_wall_create(void *obj,Item *item,unsigned parents,void *attrs,void *err) {
    if(obj!=&bridge || !parents || attrs || err || pass==1) { record_error(__LINE__); return 0; }
    if(item==&wall_disk && disk_removed && lab_lang_running() && make_dir(item->value)) {
        disk_removed=0;
        wall_resets++;
        return 1;
    }
    if(item==&sb_dir && item->refs==1) {
        long fd=syscall6(SYS_open,(long)item->value,0x100000,0,0,0,0);
        if(fd>=0 && !syscall6(SYS_close,fd,0,0,0,0,0)) return 1;
    }
    record_error(__LINE__);
    return 0;
}
unsigned lab_move_file(void *obj,uintptr_t cmd,Item *src,Item *dst,unsigned opts,void *err) {
#ifdef LAB_SNAPSHOTS
    extern unsigned lab_restore_move(void *,Item *,Item *,unsigned,void *);
    if(dst==&path) return lab_restore_move(obj,src,dst,opts,err);
#endif
    int i=wall_index(&wall_src,wall_library.value);
    if(obj!=&bridge || opts || err || pass<2 || src!=&wall_src || dst!=&wall_dst ||
       src->refs!=1 || dst->refs!=1 || i<0 || wall_index(dst,sb_dir.value)!=i ||
       !(remove_mask&(1u<<i)) || (attempt_mask&(1u<<i)) || !absent(dst->value)) {
        record_error(__LINE__); return 0;
    }
    attempts++;
    attempt_mask|=1u<<i;
    long rc=syscall6(128,(long)src->value,(long)dst->value,0,0,0,0);
    if(rc!=((source_set()&(1u<<i))?0:-2)) record_error(__LINE__);
    if(!rc) moved++;
    else if(rc==-2) missing_src++;
    return !rc;
}

// PTDefaults is dynamic. Its getter and allocation block are relocated.
// The setter boundary stores only the four flags touched by this prefix.
static char pt_type,wall_type,profile_type,connection;
void *lab_pt_class,*lab_wall_class,*lab_profile_class,*lab_pt_value;
uintptr_t lab_pt_token,lab_wall_token;
char lab_pt_block,lab_wall_block;
extern void lab_pt_make(void *),lab_wall_make(void *);
static unsigned pt_created,updates,archive_resets;
void lab_once_pt(uintptr_t *token,void *block) {
    if(token!=&lab_pt_token || block!=&lab_pt_block) record_error(__LINE__);
    dispatch_once_f(token,block,lab_pt_make);
}
void *lab_pt_alloc(void *cls) {
    if(cls!=lab_pt_class || pt_created++) record_error(__LINE__);
    return &proto;
}
void *lab_pt_init(void *o,uintptr_t cmd,const char *domain) {
    if(o!=&proto || domain!=lab_pt_name) record_error(__LINE__);
    return o;
}
void *lab_pt_hold(void *o) {
    if(o!=&proto || proto.refs++ || pass==1) record_error(__LINE__);
    return o;
}
void lab_pt_drop(void *o) {
    if(o!=&proto || proto.refs!=1) record_error(__LINE__);
    proto.refs=0;
}
static void setter(void *o,unsigned value,unsigned expected,unsigned *field) {
    if(o!=&proto || !proto.refs || *field==expected || value!=expected) record_error(__LINE__);
    *field=value;
}
void lab_clear_prototypes(void *o,uintptr_t cmd,unsigned v) { setter(o,v,1,&proto.clear); updates++; }
void lab_disable_active(void *o,uintptr_t cmd,unsigned v) { setter(o,v,0,&proto.active); updates++; }
void lab_disable_settings(void *o,uintptr_t cmd,unsigned v) { setter(o,v,0,&proto.enabled); updates++; }
void lab_clear_archives(void *o,uintptr_t cmd,unsigned v) { setter(o,v,1,&proto.archives); archive_resets++; }

typedef struct {
    void *isa;
    Item *path;
    void *options,*queue;
    unsigned *images;
} WallCache;
_Static_assert(sizeof(WallCache)==40,"PBUIWallpaperCache layout");
static WallCache wallpaper;
WallCache *lab_wall_value;
static Item wall_provider;
static Options wall_options;
static unsigned wall_requests,wall_created,wall_refs,profile_refs;
static void wallpaper_setup(void) {
    wall_files[0]=lab_wall_name0; wall_files[1]=lab_wall_name1;
    wall_files[2]=lab_wall_name2; wall_files[3]=lab_wall_name3;
    wall_files[4]=lab_wall_name4; wall_files[5]=lab_wall_name5;
    lab_pt_class=&pt_type;
    lab_wall_class=&wall_type;
    lab_profile_class=&profile_type;
}
void lab_once_wall(uintptr_t *token,void *block) {
    if(token!=&lab_wall_token || block!=&lab_wall_block) record_error(__LINE__);
    dispatch_once_f(token,block,lab_wall_make);
}
void *lab_profile_connection(void *cls) {
    if(cls!=lab_profile_class || pass || profile_refs++) record_error(__LINE__);
    return &connection;
}
unsigned lab_profile_ephemeral(void *o) {
    if(o!=&connection || profile_refs!=1) record_error(__LINE__);
    // Only the first client scenario initializes this singleton.
    return 0;
}
void lab_profile_drop(void *o) {
    if(o!=&connection || profile_refs!=1) record_error(__LINE__);
    profile_refs=0;
}
Item *lab_wall_new_provider(void *cls) {
    if(cls!=lab_current_class || wall_provider.refs || wall_created) record_error(__LINE__);
    return &wall_provider;
}
Item *lab_wall_provider_hold(Item *o) {
    if(o!=&wall_provider || o->refs++) record_error(__LINE__);
    return o;
}
void lab_wall_provider_drop(Item *o) { lab_pdrop(o); }
Options *lab_wall_options(void *cls,uintptr_t cmd,Item *o) {
    if(cls!=lab_options_class || o!=&wall_provider || o->refs!=1) record_error(__LINE__);
    wall_options.isa=cls;
    wall_options.provider=lab_phold(o);
    return &wall_options;
}
void lab_wall_options_drop(Options *o) {
    if(o!=&wall_options || o->provider!=&wall_provider) { record_error(__LINE__); return; }
    lab_pdrop(o->provider);
    o->provider=NULL;
}
WallCache *lab_wall_alloc(void *cls) {
    if(cls!=lab_wall_class || wall_created++) record_error(__LINE__);
    wallpaper.isa=cls;
    return &wallpaper;
}
WallCache *lab_wall_init(WallCache *o,uintptr_t cmd,Options *opts) {
    if(o!=&wallpaper || opts!=&wall_options || opts->provider!=&wall_provider) record_error(__LINE__);
    o->path=&wall_disk;
    o->queue=lab_lang_main;
    o->images=wall_store;
    return o;
}
void lab_previous_drop(void *prev) { if(prev) record_error(__LINE__); }
WallCache *lab_wall_hold(WallCache *o) {
    if(o!=&wallpaper || o!=lab_wall_value || wall_refs++ || (pass!=0 && pass!=3)) record_error(__LINE__);
    wall_requests++;
    return o;
}
void lab_wall_drop(WallCache *o) {
    if(o!=&wallpaper || wall_refs!=1) record_error(__LINE__);
    wall_refs=0;
}
void *lab_wall_completion(void *o,uintptr_t cmd,void *completion) {
    if(o!=&wallpaper || completion) record_error(__LINE__);
    return NULL;
}

// The image and disk callbacks must both leave the group before notification.
// Copy captures into stable storage and drain only after the caller returns.
typedef struct {
    void *isa;
    uintptr_t flags;
#ifdef __arm64e__
    void (* __ptrauth(0,1,0) invoke)(void *);
#else
    void (*invoke)(void *);
#endif
    void *descriptor,*first,*second;
} Task;
_Static_assert(__builtin_offsetof(Task,first)==32 && sizeof(Task)==48,"Wallpaper capture");
extern uintptr_t lab_descriptor[3];
static Task tasks[3];
static struct { unsigned refs,remaining,submitted,done; } wall_group;
extern void lab_wall_notify(void *),lab_wall_leave(void *),lab_wall_disk(void *);
extern void lab_schedule_wall(unsigned);
void *lab_group_create(void) {
    if(wall_group.refs || wall_group.remaining || wall_group.submitted || wall_group.done) record_error(__LINE__);
    wall_group.refs=1;
    return &wall_group;
}
void lab_group_enter(void *o) {
    if(o!=&wall_group || ++wall_group.remaining>2) record_error(__LINE__);
}
void *lab_wall_queue(unsigned qos,uintptr_t flags) {
    if(qos!=9 || flags || wall_group.remaining!=2) record_error(__LINE__);
    return lab_lang_main;
}
void lab_wall_queue_drop(void *o) { if(o!=lab_lang_main) record_error(__LINE__); }
void *lab_group_hold(void *o) {
    if(o!=&wall_group || !wall_group.refs) record_error(__LINE__);
    wall_group.refs++;
    return o;
}
void *lab_wall_ref(void *o) {
    if(o!=&wall_disk) { record_error(__LINE__); return NULL; }
    return lab_phold(o);
}
void lab_wall_unref(void *o) {
    if(!o) return;
    if(o==&wall_disk) lab_pdrop(o);
    else if(o==&wall_group && wall_group.refs) wall_group.refs--;
    else record_error(__LINE__);
}
static void capture(unsigned step,Task *block,void (*fn)(void *)) {
    Task *task=tasks+step;
    if(block->flags!=0xc0000000 || block->invoke!=fn || task->invoke ||
       block->descriptor!=(step==1?lab_image_desc:lab_descriptor)) record_error(__LINE__);
    task->invoke=block->invoke;
    task->first=block->first;
    if(step==1) task->second=block->second;
    wall_group.submitted++;
}
void lab_group_notify(void *o,void *q,Task *block) {
    if(o!=&wall_group || q!=lab_lang_main || block->first) record_error(__LINE__);
    capture(2,block,lab_wall_notify);
}
void lab_wall_images(void *images,uintptr_t cmd,Task *block) {
    if(images!=wall_store || block->first!=&wall_group) record_error(__LINE__);
    capture(0,block,lab_wall_leave);
    lab_group_hold(block->first);
}
void lab_wall_enqueue(void *q,Task *block) {
    if(q!=lab_lang_main || block->first!=&wall_disk || block->second!=&wall_group) record_error(__LINE__);
    capture(1,block,lab_wall_disk);
    lab_wall_ref(block->first);
    lab_group_hold(block->second);
}
void lab_group_leave(void *o) {
    if(o!=&wall_group || !lab_lang_running() || !wall_group.remaining) record_error(__LINE__);
    else wall_group.remaining--;
}
void lab_wall_manager_drop(FileManager *o) {
#ifdef LAB_SNAPSHOTS
    if(o!=lab_fm || manager_refs!=2) record_error(__LINE__);
#else
    if(o!=lab_fm || manager_refs!=4) record_error(__LINE__);
#endif
    else manager_refs--;
}
void lab_wall_task(unsigned step) {
    if(step!=wall_group.done || !lab_lang_running() || wall_group.remaining!=2-step) {
        record_error(__LINE__); return;
    }
    if(!step) {
        memset(wall_store,0,sizeof(wall_store));
        wall_clears++;
    }
    tasks[step].invoke(&tasks[step]);
    tasks[step].invoke=NULL;
    if(step!=2) lab_wall_unref(&wall_group);
    if(step==1) lab_wall_unref(&wall_disk);
    if(step==2) notifications++;
    wall_group.done++;
}
int lab_drain_wall(unsigned i) {
    int active=i==0 || i==3;
    CHECK(!errors && pass==i && !lab_lang_pending());
    CHECK(wall_group.submitted==(active?3:0) && wall_group.remaining==(active?2:0));
    CHECK(marker(wall_disk.value,leaf,0) && wall_store[0]==1 && wall_store[1]==2 && wall_store[2]==3);
    if(active) {
        CHECK(wall_group.refs==2 && wall_disk.refs==1);
        for(unsigned step=0;step<3;step++) {
            lab_schedule_wall(step);
            CHECK(lab_lang_pending());
            lab_lang_pump();
            CHECK(!errors && !lab_lang_pending() && wall_group.done==step+1);
        }
        wall_group.submitted=wall_group.done=0;
    }
    CHECK(!wall_group.remaining && !wall_group.refs && !wall_disk.refs && !disk_removed);
    return 1;
}
static int wallpaper_result(unsigned i,unsigned ran) {
    unsigned active=1+(i==3);
    CHECK(!errors && pt_created==1 && lab_pt_value==&proto && !proto.refs && updates==ran*3);
    CHECK(proto.clear==(i!=1) && proto.enabled==(i==1) && proto.active==(i==1));
    CHECK(proto.archives==(i==2) && archive_resets==(i>=2));
    CHECK(wall_created==1 && lab_wall_value==&wallpaper && !wall_provider.refs && !profile_refs);
    CHECK(wall_requests==active && wall_clears==active && wall_resets==active && notifications==active);
    CHECK(!wall_refs && !wall_search.refs && !wall_listing.refs && !wall_src.refs && !wall_dst.refs);
    CHECK(wall_scans==ran && wall_matches==(i<2?0:i-1));
    CHECK(attempt_mask==(i<2?0:63) && remove_mask==attempt_mask);
    CHECK(attempts==6*wall_matches && moved==(i<2?0:i==2?6:8) && missing_src==(i==3?4:0));
    CHECK(stale==(i<2?0:i==2?5:7));
#ifndef LAB_SNAPSHOTS
    if(i!=1) {
        CHECK(wall_names.refs==1 && wall_library.refs==1 && sb_dir.refs==1);
        lab_wall_list_drop(&wall_names);
        lab_pdrop(&wall_library);
        lab_pdrop(&sb_dir);
    }
#endif
    CHECK(!wall_names.refs && !wall_library.refs && !sb_dir.refs);
    for(unsigned j=0;j<6;j++) {
        unsigned tag=(source_set()&(1u<<j))?j+1:0;
        unsigned old=(stale_set()&(1u<<j))?j+11:0;
        CHECK(wall_file(wall_library.value,filename(j),i<2?tag:0,0));
        CHECK(wall_file(sb_dir.value,filename(j),i<2?old:tag,0));
    }
    CHECK(wall_file(wall_library.value,near_name,77,0) && wall_file(sb_dir.value,near_name,88,0));
    for(unsigned j=0;j<15;j++) {
        char other[]="keep-A";
        other[5]+=(char)j;
        CHECK(wall_file(wall_library.value,other,j+31,0));
    }
    for(unsigned j=0;j<3;j++) CHECK(wall_store[j]==((!i || i==3)?0:j+1));
    if(!i || i==3) {
        CHECK(enumerate_files(wall_disk.value,&children,children_names) && !children.count);
        CHECK(marker(wall_disk.value,leaf,1) && marker(wall_disk.value,leaf,0));
    } else CHECK(marker(wall_disk.value,leaf,0));
    return !errors;
}
void lab_wall_report(void) {
    say("LIBKERNEL SB wallpaper 2 login checks, 1 login, 1 multi-user skip, ");
    say_number(wall_requests); say(" cache requests\nLIBKERNEL SB wallpaper ");
    say_number(wall_created); say(" creation, "); say_number(wall_clears); say(" image clears, ");
    say_number(wall_resets); say(" directory resets, "); say_number(notifications);
    say(" group notifications\nLIBKERNEL SB wallpaper "); say_number(wall_scans);
    say(" Library scans, "); say_number(wall_matches); say(" matches, "); say_number(attempts);
    say(" move attempts, "); say_number(moved); say(" moved, "); say_number(missing_src);
    say(" missing\nLIBKERNEL SB wallpaper "); say_number(stale);
    say(" stale destinations removed, 1 empty source set, 1 matching boot untouched\n");
    say("LIBKERNEL SB wallpaper PTDefaults "); say_number(pt_created); say(" creation, ");
    say_number(updates); say(" flag updates, "); say_number(archive_resets); say(" archive reset\n");
}
