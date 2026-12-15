// Included by path_lab.c. File operations are restricted to the synthetic
// cache names on the guest RAM root. The shared iOS volume stays read-only.
#include "objc_runtime.h"
extern Counter *lab_local_object;
extern const char lab_init_name[];
typedef struct {
    void *isa;
    uintptr_t reserved[2];
    void *bridge;
} FileManager;
_Static_assert(sizeof(FileManager)==32,"File manager layout");
static FileManager instance;
FileManager *lab_fm;
static char fm_type,array_type,bridge;
void *lab_fm_class,*lab_array_class;
char lab_bridge_type;
uintptr_t lab_fm_token;
static unsigned manager_refs,created,requests,logs,scans,batches,prefix_checks,removals;
static unsigned preserved,untouched,legacy,modern;

unsigned lab_sweep_log(Item *obj,unsigned level) {
    if(obj!=&log_object || obj->refs!=1 || level!=2 || pass==1) record_error(__LINE__);
    logs++;
    return 0;
}
#ifndef __arm64e__
extern void lab_fm_make(void *);
void lab_fm_once_f(uintptr_t *token,void *capture) {
    if(token!=&lab_fm_token) record_error(__LINE__);
    dispatch_once_f(token,capture,lab_fm_make);
}
#endif
FileManager *lab_fm_alloc(void *cls) {
    if(cls!=lab_fm_class || created++) record_error(__LINE__);
    instance.isa=cls;
    manager_refs=1;
    return &instance;
}
FileManager *lab_fm_super(void **pair,const char *cmd) {
    if(pair[0]!=&instance || pair[1]!=lab_fm_class || cmd!=lab_init_name) record_error(__LINE__);
    return &instance;
}
void *lab_bridge_alloc(void *cls) {
    if(cls!=&lab_bridge_type || instance.bridge) record_error(__LINE__);
    return &bridge;
}
void *lab_bridge_init(void *obj,uintptr_t cmd,void *manager) {
    if(obj!=&bridge || manager!=&instance) record_error(__LINE__);
    return obj;
}
FileManager *lab_fm_hold(FileManager *obj) {
    if(obj!=&instance || obj!=lab_fm || instance.bridge!=&bridge || lab_fm_token!=UINTPTR_MAX)
        record_error(__LINE__);
#ifdef LAB_SNAPSHOTS
    extern int lab_lang_running(void);
    if(manager_refs++==1 && !lab_lang_running()) requests++;
#else
    if(manager_refs++==1) requests++;
#endif
    return obj;
}

const char lab_prefix0[]="com.apple.springboard-imagecache";
const char lab_prefix1[]="SpringBoardIconCache";
const char lab_prefix2[]="com.apple.SpringBoard.notificationCenterLinen";
const char lab_prefix3[]="com.apple.SpringBoard.folderSwitcherLinen";
const char lab_prefix4[]="com.apple.springboard.newsstand";
enum { total=18, prefix_count=5 };
#ifdef LAB_MIGRATION
enum { entries=total+5 };
#else
enum { entries=total };
#endif
static const char targets[prefix_count][64]={
    "com.apple.springboard-imagecache","SpringBoardIconCache.data",
    "com.apple.SpringBoard.notificationCenterLinen-x","com.apple.SpringBoard.folderSwitcherLinen",
    "com.apple.springboard.newsstand.test"
};
static const char keep[total-prefix_count][64]={
    "springboardiconcache","XSpringBoardIconCache","com.apple.SpringBoard.newsstand",
    "keep0","keep1","keep2","keep3","keep4","keep5","keep6","keep7","keep8","keep9"
};
typedef struct {
    unsigned refs,count;
    uintptr_t mutations;
    const char *items[entries];
} List;
typedef struct {
    uintptr_t index;
    const char **items;
    uintptr_t *mutations;
    uintptr_t extra[5];
} State;
static List prefixes,listing;
static char names[entries][64];
static Item candidate;
static unsigned removed;
List *lab_array_alloc(void *cls) {
    if(cls!=lab_array_class || prefixes.refs) record_error(__LINE__);
    prefixes.refs=1;
    return &prefixes;
}
List *lab_prefix_array(List *list,uintptr_t cmd,const char *first,...) {
    // Darwin arm64 passes the first fixed object in x2 and the rest on the stack.
    __builtin_va_list args;
    __builtin_va_start(args,first);
    list->items[0]=first;
    for(unsigned i=1;i<prefix_count;i++) list->items[i]=__builtin_va_arg(args,const char *);
    const char *end=__builtin_va_arg(args,const char *);
    __builtin_va_end(args);
    list->count=prefix_count;
    if(list!=&prefixes || end || first!=lab_prefix0 || list->items[1]!=lab_prefix1 ||
       list->items[2]!=lab_prefix2 || list->items[3]!=lab_prefix3 || list->items[4]!=lab_prefix4)
        record_error(__LINE__);
    return list;
}
List *lab_list_hold(List *list) {
    if(list!=&prefixes && list!=&listing) { record_error(__LINE__); return NULL; }
    list->refs++;
    return list;
}
void lab_list_drop(List *list) {
    if((list!=&prefixes && list!=&listing) || !list->refs) record_error(__LINE__);
    else list->refs--;
}
size_t lab_enumerate(List *list,uintptr_t cmd,State *state,const char **buffer,size_t count) {
    if(!list || !list->refs || state->index>list->count || count!=16) {
        record_error(__LINE__);
        return 0;
    }
    size_t n=list->count-state->index;
    if(n>count) n=count;
    if(list==&listing && n) batches++;
    state->items=buffer;
    state->mutations=&list->mutations;
    for(size_t i=0;i<n;i++) buffer[i]=list->items[state->index++];
    return n;
}
unsigned lab_has_prefix(const char *name,uintptr_t cmd,const char *prefix) {
    prefix_checks++;
    return !strncmp(name,prefix,strlen(prefix));
}
static int cache_root(const char *dir) {
    char expected[capacity];
    strlcpy(expected,library(),capacity);
    strlcat(expected,"/Caches",capacity);
    return !strcmp(expected,dir);
}
static int join_cache(char *out,const char *dir,const char *name) {
    if(!cache_root(dir) || !name || !*name || *name=='.' || strchr(name,'/')) return 0;
    return strlcpy(out,dir,capacity)<capacity && strlcat(out,"/",capacity)<capacity &&
           strlcat(out,name,capacity)<capacity;
}
Item *lab_cache_path(Item *dir,uintptr_t cmd,const char *name) {
    if(dir!=&root || !dir->refs || candidate.refs || !join_cache(candidate.value,dir->value,name))
        record_error(__LINE__);
    return &candidate;
}
static int target_number(const char *full) {
    char exact[capacity];
    for(unsigned i=0;i<prefix_count;i++)
        if(join_cache(exact,root.value,targets[i]) && !strcmp(exact,full)) return (int)i;
    return -1;
}
#ifdef LAB_MIGRATION
static unsigned remove_persistent(void *,Item *,void *);
#endif
unsigned lab_unlink_cache(void *obj,uintptr_t cmd,Item *item,void *err) {
#ifdef LAB_MIGRATION
#ifdef LAB_WALLPAPER
#ifdef LAB_SNAPSHOTS
    extern int lab_snapshot_target(Item *);
    extern unsigned lab_snapshot_remove(void *,Item *,void **);
    if(lab_snapshot_target(item)) return lab_snapshot_remove(obj,item,err);
#endif
    extern unsigned lab_wall_remove(void *,Item *,void *);
    extern int lab_wall_target(Item *);
    if(lab_wall_target(item)) return lab_wall_remove(obj,item,err);
#endif
    if(item!=&candidate) return remove_persistent(obj,item,err);
#endif
    int i=target_number(candidate.value);
    if(obj!=&bridge || item!=&candidate || item->refs!=1 || err || i<0 || pass==1 ||
       (removed&(1u<<i)) || syscall6(10,(long)item->value,0,0,0,0,0)) {
        record_error(__LINE__);
        return 0;
    }
    removed|=1u<<i;
    removals++;
    return 1;
}
// XNU getdirentries64 lays out d_reclen, d_namlen and d_name at 16, 18 and 21.
static int enumerate_files(const char *dir,List *result,char storage[][64]) {
    unsigned char buffer[4096];
    int64_t base=0;
    long fd=syscall6(SYS_open,(long)dir,0x100000,0,0,0,0);
    if(fd<0) return 0;
    result->count=0;
    result->mutations++;
    for(;;) {
        long n=syscall6(344,fd,(long)buffer,sizeof(buffer),(long)&base,0,0);
        if(n==-4) continue;
        if(n<0 || n>(long)sizeof(buffer)) goto bad;
        if(!n) break;
        for(long off=0;off<n;) {
            if(n-off<22) goto bad;
            uint16_t record,length;
            memcpy(&record,buffer+off+16,2);
            memcpy(&length,buffer+off+18,2);
            if(record<22 || record>n-off || !length || length>=64 || 21+length>=record) goto bad;
            const char *name=(const char *)buffer+off+21;
            if(strnlen(name,length+1)!=length || strchr(name,'/')) goto bad;
            if(strcmp(name,".") && strcmp(name,"..")) {
                unsigned i=result->count;
                if(i==entries) goto bad;
                memcpy(storage[i],name,length+1);
                result->items[i]=storage[i];
                result->count++;
            }
            off+=record;
        }
    }
    return syscall6(SYS_close,fd,0,0,0,0,0)==0;
bad:
    syscall6(SYS_close,fd,0,0,0,0,0);
    return 0;
}
List *lab_directory(void *obj,uintptr_t cmd,Item *dir,void *err) {
#ifdef LAB_WALLPAPER
    extern List *lab_wall_read(void *,Item *,void *);
    if(dir==&wall_library) return lab_wall_read(obj,dir,err);
#endif
    if(obj!=&bridge || dir!=&root || !dir->refs || err || listing.refs ||
       !cache_root(dir->value) || !enumerate_files(dir->value,&listing,names) || listing.count!=entries) {
        record_error(__LINE__);
        return NULL;
    }
    scans++;
    return &listing;
}
void lab_modern(void) {
    if(pass!=0 && pass!=3) record_error(__LINE__);
    modern++;
}
void lab_legacy(void) {
    if(pass!=2) record_error(__LINE__);
    legacy++;
}
#ifdef LAB_MIGRATION
#include "migration_lab.h"
#ifdef LAB_WALLPAPER
#include "wallpaper_lab.h"
#ifdef LAB_SNAPSHOTS
#include "snapshot_lab.h"
#ifdef LAB_CHRONO
#include "chrono_lab.h"
#endif
#endif
#endif
#endif
int lab_sweep_setup(void) {
#ifdef LAB_MIGRATION
    migration_setup();
#ifdef LAB_WALLPAPER
    wallpaper_setup();
#endif
#endif
    lab_fm_class=&fm_type;
    lab_array_class=&array_type;
    return 1;
}
// Mount only the synthetic guest Caches directory. Each pass gets its own
// writable ramfs. The APFS fixtures are visible again after unmount.
static const char fixture[]="cache fixture\n";
static char mounted[capacity];
static int seed(const char *name) {
    char full[capacity];
    CHECK(join_cache(full,mounted,name));
    long fd=syscall6(SYS_open,(long)full,O_WRONLY|0x200|0x800,0600,0,0,0);
    CHECK(fd>=0);
    long n=syscall6(SYS_write,fd,(long)fixture,sizeof(fixture)-1,0,0,0);
    CHECK(!syscall6(SYS_close,fd,0,0,0,0,0) && n==sizeof(fixture)-1);
    return 1;
}
static int inspect_cache(const char *,int);
static int begin_cache(void) {
    strlcpy(mounted,library(),capacity);
    strlcat(mounted,"/Caches",capacity);
    CHECK(cache_root(mounted));
    strlcpy(root.value,mounted,capacity);
    for(unsigned i=0;i<prefix_count;i++) CHECK(inspect_cache(targets[i],0));
    for(unsigned i=0;i<total-prefix_count;i++) CHECK(inspect_cache(keep[i],0));
    long result=syscall6(167,(long)"ramfs",(long)mounted,0,(long)"ramfs",0,0);
    if(result<0) { say("ramfs mount errno "); say_number(-result); say("\n"); }
    CHECK(!result);
    for(unsigned i=0;i<prefix_count;i++) CHECK(seed(targets[i]));
    for(unsigned i=0;i<total-prefix_count;i++) CHECK(seed(keep[i]));
#ifdef LAB_MIGRATION
    CHECK(seed_containers(mounted));
#ifdef LAB_WALLPAPER
    CHECK(seed_wallpaper());
#ifdef LAB_SNAPSHOTS
    CHECK(seed_snapshots());
#ifdef LAB_CHRONO
    CHECK(seed_chrono());
#endif
#endif
#endif
#endif
    return 1;
}
static int inspect_cache(const char *name,int gone) {
    char full[capacity],data[sizeof(fixture)];
    CHECK(join_cache(full,root.value,name));
    long fd=syscall6(SYS_open,(long)full,0,0,0,0,0);
    if(gone) {
        CHECK(fd==-2 && target_number(full)>=0);
    } else {
        CHECK(fd>=0);
        long n=syscall6(SYS_read,fd,(long)data,sizeof(data),0,0,0);
        CHECK(!syscall6(SYS_close,fd,0,0,0,0,0) && n==sizeof(fixture)-1);
        CHECK(!memcmp(fixture,data,sizeof(fixture)-1));
    }
    return 1;
}
int lab_sweep_result(unsigned i,void **frame) {
    unsigned ran=i+1-(i>=1);
    CHECK(i==pass && !errors && created==1 && lab_fm==&instance && instance.bridge==&bridge);
    CHECK(requests==ran && scans==ran && logs==ran && batches==2*ran);
    CHECK(prefix_checks==entries*prefix_count*ran && removals==prefix_count*ran);
    CHECK(legacy==(i>=2) && modern+legacy==ran && !listing.refs && !candidate.refs);
    if(i==1) {
        CHECK(unchanged==1 && !removed && manager_refs==1 && !prefixes.refs);
        strlcpy(root.value,library(),capacity);
        strlcat(root.value,"/Caches",capacity);
        untouched+=total;
    } else {
        CHECK(removed==31 && frame[56/8]==lab_local_object && frame[248/8]==&prefixes);
#ifdef LAB_SNAPSHOTS
        CHECK(frame[312/8]==&root && frame[320/8]==lab_fm && manager_refs==1);
        CHECK(!prefixes.refs && !root.refs && cache_root(root.value));
#else
        CHECK(frame[312/8]==&root && frame[320/8]==lab_fm && manager_refs==3);
        CHECK(prefixes.refs==1 && root.refs==1 && cache_root(root.value));
        lab_list_drop(&prefixes);
        lab_pdrop(&root);
        objc_release(lab_local_object);
        manager_refs-=2;
#endif
        preserved+=total-prefix_count;
    }
    for(unsigned j=0;j<prefix_count;j++) CHECK(inspect_cache(targets[j],i!=1));
    for(unsigned j=0;j<total-prefix_count;j++) CHECK(inspect_cache(keep[j],0));
#ifdef LAB_MIGRATION
    CHECK(migration_result(i,ran));
#ifdef LAB_WALLPAPER
    CHECK(wallpaper_result(i,ran));
#ifdef LAB_SNAPSHOTS
    CHECK(snapshot_result(i,ran));
#endif
#endif
#endif
    CHECK(cache_root(mounted) && !syscall6(159,(long)mounted,0,0,0,0,0));
    // Unmount must reveal the unmodified APFS files.
    for(unsigned j=0;j<prefix_count;j++) CHECK(inspect_cache(targets[j],0));
    removed=0;
    return !errors;
}
void lab_sweep_report(void) {
    say("LIBKERNEL SB restore NSFileManager "); say_number(created); say(" creation, ");
    say_number(requests); say(" requests, "); say_number(unchanged); say(" matching boot skipped\n");
    say("LIBKERNEL SB restore "); say_number(scans); say(" cache scans, ");
    say_number(batches); say(" batches, "); say_number(entries*scans); say(" entries, ");
    say_number(prefix_checks); say(" prefix checks\nLIBKERNEL SB restore "); say_number(removals);
    say(" removals, "); say_number(preserved); say(" preserved, ");
    say_number(untouched); say(" untouched, "); say_number(legacy); say(" legacy, ");
    say_number(modern); say(" other\n");
#ifdef LAB_MIGRATION
    migration_report();
#endif
}
