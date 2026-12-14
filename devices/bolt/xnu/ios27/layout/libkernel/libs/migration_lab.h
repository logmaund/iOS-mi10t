// Included by restore_lab.h. The synthetic system tree lives under the same
// disposable mount. No writable paths outside this mount are accepted.
static char factory_type,current_type,system_type,url_type,dir_key;
char lab_url_enum_type;
void *lab_factory_class,*lab_current_class,*lab_system_class,*lab_url_class;
static void *key;
void **lab_key_cell;
const char lab_cache_component[]="Caches",lab_cache_extension[]="sharedimagecache";
static Item init_provider,providers[2],roots[2],system_library,urls[entries],ext,truth[2],image_path;
static List pair_list,resource_keys,children;
static char children_names[entries][64];
static unsigned made,paths_seen,visited,deleted,dirs,resource_keys_read,selected;
static const char old_dir[]="old.sharedimagecache",similar[]="old.SharedImageCache";
static const char regular[]="file.sharedimagecache",leaf[]="data";
static int scoped(const char *p) {
    size_t n=strlen(roots[0].value);
    return cache_root(roots[0].value) && !strncmp(p,roots[0].value,n) && p[n]=='/' &&
           !strstr(p,"/../") && !strstr(p,"//") && !strchr(p,'\\');
}
static int component(char *dst,const char *dir,const char *name) {
    return name && *name && *name!='.' && !strchr(name,'/') &&
           strlcpy(dst,dir,capacity)<capacity && strlcat(dst,"/",capacity)<capacity &&
           strlcat(dst,name,capacity)<capacity && scoped(dst);
}
static int make_dir(const char *p) {
    return scoped(p) && !syscall6(136,(long)p,0700,0,0,0,0);
}
static int marker(const char *dir,const char *name,int write) {
    char full[capacity],data[8];
    if(!component(full,dir,name)) return 0;
    long fd=syscall6(SYS_open,(long)full,write?O_WRONLY|0x200|0x800:0,0600,0,0,0);
    if(fd<0) return 0;
    long n=write?syscall6(SYS_write,fd,(long)"image",5,0,0,0):
                 syscall6(SYS_read,fd,(long)data,sizeof(data),0,0,0);
    return !syscall6(SYS_close,fd,0,0,0,0,0) && n==5 && (write || !memcmp(data,"image",5));
}
static int delete_marker_dir(const char *dir) {
    char full[capacity];
    return component(full,dir,leaf) && marker(dir,leaf,0) &&
           !syscall6(10,(long)full,0,0,0,0,0) && !syscall6(137,(long)dir,0,0,0,0,0);
}
static int absent(const char *p) {
    long fd=syscall6(SYS_open,(long)p,0,0,0,0,0);
    if(fd>=0) syscall6(SYS_close,fd,0,0,0,0,0);
    return fd==-2;
}
static void seed_stores(void);
static int seed_containers(const char *mounted) {
    char p[capacity],dir[capacity];
    CHECK(cache_root(mounted));
    seed_stores();
    strlcpy(roots[0].value,mounted,capacity);
    CHECK(component(p,mounted,"System") && make_dir(p));
    CHECK(component(system_library.value,p,"Library") && make_dir(system_library.value));
    CHECK(component(roots[1].value,system_library.value,"Caches") && make_dir(roots[1].value));
    for(unsigned j=0;j<2;j++) {
        CHECK(component(dir,roots[j].value,old_dir) && make_dir(dir) && marker(dir,leaf,1));
        CHECK(component(dir,roots[j].value,similar) && make_dir(dir) && marker(dir,leaf,1));
        CHECK(marker(roots[j].value,regular,1));
    }
    CHECK(component(image_path.value,mounted,"Persistent") && make_dir(image_path.value));
    CHECK(marker(image_path.value,leaf,1));
    return 1;
}

void *lab_identity(void *o) { return o; }
// Every URL, provider and array in this slice starts with an unsigned count.
static unsigned *reference(void *o) {
    if(!o) return NULL;
    if(o==&pair_list || o==&resource_keys || o==&children) return &((List *)o)->refs;
    if(o==&init_provider || o==&system_library || o==&ext) return &((Item *)o)->refs;
    for(unsigned j=0;j<2;j++)
        if(o==&providers[j] || o==&roots[j] || o==&truth[j]) return &((Item *)o)->refs;
    record_error(__LINE__);
    return NULL;
}
void *lab_mig_hold(void *o) {
    unsigned *refs=reference(o);
    if(refs) (*refs)++;
    return o;
}
void lab_mig_drop(void *o) {
    unsigned *refs=reference(o);
    if(refs && !*refs) record_error(__LINE__);
    else if(refs) (*refs)--;
}
unsigned lab_migration_log(Item *o,unsigned level) {
    if(o!=&log_object || o->refs!=1 || level!=2 || pass==1) record_error(__LINE__);
    return 0;
}
static unsigned init_requests,options_stored,options_released;
Item *lab_provider_new(void *cls) {
#ifdef LAB_WALLPAPER
    extern Item *lab_wall_new_provider(void *);
    if(!pass && init_requests) return lab_wall_new_provider(cls);
#endif
    if(!pass && cls==lab_current_class && !init_requests++) return &init_provider;
    if(pass!=2 || made>=2 || cls!=(made?lab_system_class:lab_current_class)) {
        record_error(__LINE__); return NULL;
    }
    return &providers[made++];
}
List *lab_provider_array(void *cls,uintptr_t cmd,Item **a,size_t count) {
    if(cls!=lab_array_class || count!=2 || made!=2) { record_error(__LINE__); return NULL; }
    for(unsigned i=0;i<2;i++) {
        if(a[i]!=&providers[i] || a[i]->refs!=1) record_error(__LINE__);
        pair_list.items[i]=(const char *)a[i];
    }
    pair_list.count=2;
    return &pair_list;
}
extern Item *lab_current_path(Item *),*lab_system_path(Item *);
Item *lab_caches_url(Item *o) {
    if(pass!=2 || paths_seen>=2 || o!=&providers[paths_seen] || pair_list.refs!=1) {
        record_error(__LINE__); return NULL;
    }
    selected=paths_seen++;
    return selected?lab_system_path(o):lab_current_path(o);
}
Item *lab_file_url(void *cls,uintptr_t cmd,Item *item) {
    if(cls!=lab_url_class || item!=&root || item->refs!=2 || strcmp(item->value,roots[0].value))
        record_error(__LINE__);
    return &roots[0];
}
Item *lab_system_library(Item *o) {
    if(o!=&providers[1]) record_error(__LINE__);
    return &system_library;
}
Item *lab_append_caches(Item *o,uintptr_t cmd,const char *name) {
    char path[capacity];
    if(o!=&system_library || name!=lab_cache_component || !component(path,o->value,name) ||
       strcmp(path,roots[1].value)) record_error(__LINE__);
    return &roots[1];
}
List *lab_property_array(void *cls,uintptr_t cmd,void **a,size_t count) {
    if(cls!=lab_array_class || count!=1 || a[0]!=key || resource_keys.refs) record_error(__LINE__);
    resource_keys.count=1;
    resource_keys.items[0]=a[0];
    return &resource_keys;
}
void lab_enum_error(void) { record_error(__LINE__); }
List *lab_urls_alloc(void *cls) {
    if(cls!=&lab_url_enum_type || children.refs) record_error(__LINE__);
    return &children;
}
List *lab_urls_init(List *o,uintptr_t cmd,Item *dir,List *keys,size_t options,uintptr_t *block) {
    if(o!=&children || dir!=&roots[selected] || dir->refs!=2 || keys!=&resource_keys || !keys->refs ||
       options!=1 || block[1]!=0xc0000000 || block[4]!=(uintptr_t)dir ||
       !enumerate_files(dir->value,o,children_names) || o->count!=(selected?3:18)) {
        record_error(__LINE__); return NULL;
    }
    for(unsigned i=0;i<o->count;i++) {
        if(!component(urls[i].value,dir->value,o->items[i])) record_error(__LINE__);
        o->items[i]=(const char *)&urls[i];
    }
    return o;
}
unsigned lab_resource(Item *url,uintptr_t cmd,Item **out,void *k,void **err) {
    if(k!=key || *err || *out || !children.refs || !scoped(url->value)) {
        record_error(__LINE__); return 0;
    }
    long fd=syscall6(SYS_open,(long)url->value,0x100000,0,0,0,0);
    if(fd>=0) {
        if(syscall6(SYS_close,fd,0,0,0,0,0)) record_error(__LINE__);
        dirs++;
    } else if(fd!=-20) { record_error(__LINE__); return 0; }
    *out=&truth[fd>=0];
    visited++;
    return 1;
}
unsigned lab_is_dir(Item *value) {
    if((value!=truth && value!=truth+1) || !value->refs) record_error(__LINE__);
    resource_keys_read++;
    return value==truth+1;
}
Item *lab_extension(Item *url) {
    const char *dot=NULL;
    for(const char *p=url->value;*p;p++) {
        if(*p=='/') dot=NULL;
        if(*p=='.') dot=p;
    }
    if(ext.refs) record_error(__LINE__);
    strlcpy(ext.value,dot?dot+1:"",capacity);
    return &ext;
}
unsigned lab_extension_equal(Item *item,uintptr_t cmd,const char *suffix) {
    if(item!=&ext || suffix!=lab_cache_extension || !item->refs) record_error(__LINE__);
    return !strcmp(item->value,suffix);
}
unsigned lab_remove_directory(void *obj,uintptr_t cmd,Item *url,void **err) {
    char exact[capacity];
    if(obj!=&bridge || pass!=2 || *err || selected!=deleted ||
       !component(exact,roots[selected].value,old_dir) || strcmp(url->value,exact) ||
       !delete_marker_dir(exact)) { record_error(__LINE__); return 0; }
    deleted++;
    return 1;
}

// BSUIMappedImageCache uses four slots in this callback. Its initializer and
// the two backing stores are local to this workload.
typedef struct { unsigned keys[3]; } Store;
typedef struct {
    void *isa;
    const char *name;
    uintptr_t reserved;
    Item *path;
    void *queue;
    Store *stores[2];
    void *completion_queue;
} Image;
_Static_assert(__builtin_offsetof(Image,path)==24 && __builtin_offsetof(Image,stores)==40,"Cache layout");
typedef struct Capture {
    void *isa;
    uintptr_t flags;
#ifdef __arm64e__
    void (* __ptrauth(0,1,0) invoke)(void *);
#else
    void (*invoke)(void *);
#endif
    void *descriptor;
    Image *image;
    void *completion;
} Capture;
static Capture pending_image;
static Image persistent;
Image *lab_persistent;
static Store stores[2];
static void seed_stores(void) {
    for(unsigned j=0;j<2;j++) for(unsigned k=0;k<3;k++) stores[j].keys[k]=1+j*3+k;
}
static char image_type,options_type,front;
void *lab_options_class;
typedef struct { void *isa; Item *provider; } Options;
static Options opts;
static unsigned name_refs,option_refs;
static void *front_value;
void **lab_front_cell,*lab_image_class;
uintptr_t lab_image_token,lab_image_desc[3];
char lab_image_block;
const char lab_persistent_name[]="Persistent";
extern void *lab_lang_main;
extern void lab_image_make(void *),lab_image_invoke(void *),lab_schedule_image(void *),lab_lang_pump(void);
extern int lab_lang_pending(void),lab_lang_running(void);
static unsigned image_requests,image_inits,queued,drained,clears,resets,image_refs;
static FileManager fresh;
static char fresh_bridge;
static unsigned fresh_live,removed_disk;
static void migration_setup(void) {
    lab_factory_class=&factory_type;
    lab_current_class=&current_type;
    lab_system_class=&system_type;
    lab_url_class=&url_type;
    key=&dir_key;
    lab_key_cell=&key;
    lab_image_class=&image_type;
    lab_options_class=&options_type;
    front_value=&front;
    lab_front_cell=&front_value;
    lab_image_desc[1]=sizeof(Capture);
}
unsigned lab_frontboard(void *o) {
    if(o!=&front || pass==1) record_error(__LINE__);
    return 1;
}
void lab_once_image(uintptr_t *token,void *block) {
    if(token!=&lab_image_token || block!=&lab_image_block) record_error(__LINE__);
    dispatch_once_f(token,block,lab_image_make);
}
Image *lab_image_alloc(void *cls) {
    if(cls!=lab_image_class || image_inits++) record_error(__LINE__);
    persistent.isa=cls;
    return &persistent;
}
const char *lab_name_hold(void *obj,uintptr_t cmd,const char *name) {
    if(obj!=&persistent || name!=lab_persistent_name || name_refs++) record_error(__LINE__);
    return name;
}
void lab_name_drop(const char *name) {
    if(name!=lab_persistent_name || name_refs!=1) record_error(__LINE__);
    name_refs=0;
}
Options *lab_options_new(void *cls) {
    if(cls!=lab_options_class || opts.isa) record_error(__LINE__);
    opts.isa=cls;
    return &opts;
}
void lab_provider_store(Item **dest,Item *value) {
    if(dest!=&opts.provider || opts.provider || value!=&init_provider || value->refs!=2 ||
       options_stored++) { record_error(__LINE__); return; }
    *dest=lab_mig_hold(value);
}
Options *lab_options_hold(Options *o) {
    if(o!=&opts || option_refs++) record_error(__LINE__);
    return o;
}
void lab_options_drop(Options *o) {
    if(o!=&opts || option_refs!=1 || opts.provider!=&init_provider || init_provider.refs!=1)
        record_error(__LINE__);
    lab_mig_drop(opts.provider);
    opts.provider=NULL;
    option_refs=0;
    options_released++;
}
Image *lab_image_configure(Image *o,uintptr_t cmd,const char *name,Options *options) {
    if(options!=&opts || opts.provider!=&init_provider || init_provider.refs!=1 ||
       !name_refs || !option_refs) record_error(__LINE__);
    if(o!=&persistent || name!=lab_persistent_name || !lab_lang_main) record_error(__LINE__);
    o->name=name;
    o->path=&image_path;
    o->queue=lab_lang_main;
    for(unsigned i=0;i<2;i++) o->stores[i]=&stores[i];
    image_refs=1;
    return o;
}
void lab_release_previous(void *o,void *previous) {
    if(previous || lab_persistent!=&persistent) record_error(__LINE__);
}
Image *lab_image_hold(Image *o) {
    if(o!=lab_persistent || o!=&persistent || image_refs!=1 || lab_image_token!=UINTPTR_MAX)
        record_error(__LINE__);
    image_requests++;
    image_refs++;
    return o;
}
void lab_image_drop(Image *o) {
    if(o!=&persistent || image_refs!=3) record_error(__LINE__);
    else image_refs--;
}
void *lab_nil_completion(void *o,uintptr_t cmd,void *completion) {
    if(o!=&persistent || completion) record_error(__LINE__);
    return NULL;
}
void *lab_hold_nil(void *o) {
    if(o) record_error(__LINE__);
    return NULL;
}
void lab_check_queue(void *q) {
    if(q!=lab_lang_main || lab_lang_pending() || lab_lang_running()) record_error(__LINE__);
}
void lab_image_enqueue(void *q,Capture *block) {
    if(q!=lab_lang_main || block->flags!=0xc0000000 || block->descriptor!=lab_image_desc ||
       block->invoke!=lab_image_invoke || block->image!=&persistent || block->completion ||
       pending_image.image || image_refs!=2) { record_error(__LINE__); return; }
    // Copy captures before the stack block expires. Assigning the typed
    // invoke field re-signs it for the destination slot on ARM64e.
    pending_image.invoke=block->invoke;
    pending_image.image=block->image;
    image_refs++;
    queued++;
    lab_schedule_image(q);
}
void lab_image_task(void) {
    if(!lab_lang_running() || pending_image.image!=lab_persistent || image_refs!=2)
        record_error(__LINE__);
    pending_image.invoke(&pending_image);
    pending_image.image=NULL;
    image_refs--;
    drained++;
}
void lab_memory_clear(Store *s) {
    if(s!=&stores[clears%2] || !lab_lang_running() || !s->keys[0] || !s->keys[1])
        record_error(__LINE__);
    memset(s,0,sizeof(*s));
    clears++;
}
FileManager *lab_fresh_manager(void *cls) {
    if(cls!=lab_fm_class || fresh_live++ || clears!=2*queued) record_error(__LINE__);
    fresh.isa=cls;
    fresh.bridge=&fresh_bridge;
    return &fresh;
}
static unsigned remove_persistent(void *obj,Item *item,void *err) {
    char exact[capacity];
    if(obj!=&fresh_bridge || !fresh_live || removed_disk || pass==1 || item!=&image_path || err ||
       !component(exact,root.value,lab_persistent_name) || strcmp(item->value,exact) ||
       !delete_marker_dir(exact) || !absent(exact)) { record_error(__LINE__); return 0; }
    removed_disk=1;
    return 1;
}
unsigned lab_create_directory(void *obj,uintptr_t cmd,Item *item,unsigned intermediates,void *attrs,void *err) {
#ifdef LAB_WALLPAPER
    extern unsigned lab_wall_create(void *,Item *,unsigned,void *,void *);
    if(obj==&bridge) return lab_wall_create(obj,item,intermediates,attrs,err);
#endif
    if(obj!=&fresh_bridge || !fresh_live || !removed_disk || item!=&image_path || !intermediates ||
       attrs || err || !make_dir(item->value)) { record_error(__LINE__); return 0; }
    removed_disk=0;
    resets++;
    return 1;
}
void lab_fresh_release(FileManager *o) {
    if(o!=&fresh || fresh_live!=1 || removed_disk) record_error(__LINE__);
    fresh_live=0;
}
int lab_drain_images(unsigned i) {
    CHECK(pass==i && !errors && lab_lang_pending()==(i!=1));
    CHECK(drained==resets && clears==2*drained && queued==drained+(i!=1));
    CHECK(marker(image_path.value,leaf,0));
    if(i!=1) lab_lang_pump();
    CHECK(!lab_lang_pending() && drained==queued && !pending_image.image);
    return !errors;
}
static int migration_result(unsigned i,unsigned ran) {
    unsigned migrated=i>=2;
    CHECK(made==2*migrated && paths_seen==made && deleted==made && visited==21*migrated);
    CHECK(resource_keys_read==visited && dirs==6*migrated && !ext.refs && !system_library.refs);
    CHECK(!pair_list.refs && !resource_keys.refs && !children.refs);
    CHECK(init_requests==1 && options_stored==1 && options_released==1);
    CHECK(!option_refs && !name_refs && !opts.provider && !init_provider.refs);
    CHECK(image_inits==1 && image_refs==1 && image_requests==ran && queued==ran && drained==ran);
    CHECK(clears==2*ran && resets==ran && !fresh_live && !removed_disk);
    char dir[capacity];
    for(unsigned j=0;j<2;j++) {
        CHECK(!roots[j].refs && !providers[j].refs && !truth[j].refs);
        CHECK(component(dir,roots[j].value,old_dir));
        CHECK(i==2 ? absent(dir) : marker(dir,leaf,0));
        CHECK(component(dir,roots[j].value,similar) && marker(dir,leaf,0));
        CHECK(marker(roots[j].value,regular,0));
        for(unsigned k=0;k<3;k++) CHECK(stores[j].keys[k]==(i==1?1+j*3+k:0));
    }
    if(i==1) CHECK(marker(image_path.value,leaf,0));
    else {
        CHECK(enumerate_files(image_path.value,&children,children_names) && !children.count);
        CHECK(marker(image_path.value,leaf,1) && marker(image_path.value,leaf,0));
    }
    return !errors;
}
static void migration_report(void) {
    say("LIBKERNEL SB migration "); say_number(made); say(" providers, "); say_number(paths_seen);
    say(" URLs, "); say_number(visited); say(" entries, "); say_number(deleted); say(" directory removals\n");
    say("LIBKERNEL SB migration "); say_number(init_requests);
    say(" current provider for Persistent, "); say_number(options_released); say(" options store released\n");
    say("LIBKERNEL SB migration "); say_number(image_requests); say(" image requests, ");
    say_number(image_inits); say(" initialization, "); say_number(queued); say(" queued, ");
    say_number(drained); say(" drained\nLIBKERNEL SB migration "); say_number(clears);
    say(" memory clears, "); say_number(resets); say(" disk resets, 1 matching boot untouched\n");
}
