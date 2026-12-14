// Narrow Foundation adapters. The user roots are fixtures on the guest APFS
// RAM disk. Every byte of the restore identifier comes from XNU read(2).
#include "init.h"
#include "../../utf8.h"
#include "byte_strings.h"
#define CHECK(e) do { if(!(e)) { say("LIBKERNEL path failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern void dispatch_once_f(uintptr_t *,void *,void (*)(void *));
extern void *lab_text_class;
enum { capacity=96, max_parts=8 };
typedef struct {
    unsigned refs,count;
    char value[capacity];
    const char *items[max_parts];
} Item;
static Item search,root,components,combined,path,file,error,domain,log_object;
Item lab_suffix;
static Item *domain_key;
Item **lab_domain_cell;
char lab_path_store,lab_search_block;
unsigned char lab_search_flags;
uintptr_t lab_array_observer,lab_search_token;
static char data_type;
void *lab_data_class;
static unsigned errors,pass,initializations,searches,joins,opens,closes,decoded,missing,invalid;
static unsigned comparisons,matches,unchanged,debug_logs,error_logs;
static unsigned char bytes[capacity];
static size_t size;
static unsigned code;
static int pending;
static void record_error(unsigned line) {
    if(!errors++) {
        say("LIBKERNEL path adapter failure "); say_number(line);
        say(" pass "); say_number(pass); say("\n");
    }
}
Item *lab_phold(Item *item) {
    if(item) item->refs++;
    return item;
}
void lab_pdrop(Item *item) {
    if(!item) return;
    if(!item->refs) record_error(__LINE__);
    else item->refs--;
}
Item *lab_preturn(Item *item) {
    lab_pdrop(item);
    return item;
}
static void initialize(void *arg) {
    if(arg!=&lab_search_block || initializations++) record_error(__LINE__);
    lab_search_flags=0;
}
void lab_search_once(uintptr_t *token,void *block) {
    if(token!=&lab_search_token || block!=&lab_search_block) record_error(__LINE__);
    dispatch_once_f(token,block,initialize);
}
static const char *library(void) {
    // Inline the characters to avoid absolute pointers in the static interpreter.
    static const char roots[4][24]={
        "/var/new/Library","/var/mobile/Library","/var/other/Library","/var/invalid/Library"
    };
    return roots[pass];
}
#ifdef LAB_WALLPAPER
static Item wall_search,wall_library;
#endif
Item *lab_search_user(unsigned directory,unsigned mask,unsigned expand) {
#ifdef LAB_WALLPAPER
    if(directory==5 && root.refs) {
        if(mask!=1 || expand!=1 || root.refs!=1 || wall_search.refs || pass==1) record_error(__LINE__);
        wall_search.count=1;
        wall_search.items[0]=wall_library.value;
        return &wall_search;
    }
#endif
#ifdef LAB_RESTORE
    if(directory==13) {
#ifdef LAB_MIGRATION
        if(root.refs) {
            if(mask!=1 || expand!=1 || search.refs || pass!=2 || root.refs!=1) record_error(__LINE__);
            return &search;
        }
#endif
        if(mask!=1 || expand!=1 || search.refs || root.refs) record_error(__LINE__);
        strlcpy(root.value,library(),capacity);
        strlcat(root.value,"/Caches",capacity);
        return &search;
    }
#endif
    if(directory!=5 || mask!=1 || expand!=1 || searches++!=pass) record_error(__LINE__);
    strlcpy(root.value,library(),capacity);
    search.count=1;
    search.items[0]=root.value;
    return &search;
}
size_t lab_path_count(Item *array) {
    if(array!=&search) record_error(__LINE__);
    return array->count;
}
Item *lab_path_index(Item *array,uintptr_t cmd,size_t i) {
#ifdef LAB_WALLPAPER
    if(array==&wall_search && !i && array->count==1 && array->items[0]==wall_library.value)
        return &wall_library;
#endif
    if(array!=&search || i || array->count!=1 || array->items[0]!=root.value) record_error(__LINE__);
    return &root;
}
size_t lab_path_length(Item *item) {
    if(item!=&root || !item->refs || !item->value[0] || strnlen(item->value,capacity)>=capacity) {
        record_error(__LINE__);
        return 0;
    }
    return strlen(item->value);
}
void lab_path_zero(void *p,size_t n) {
    if(n>2*capacity) { record_error(__LINE__); return; }
    memset(p,0,n);
}
void lab_get_chars(Item *item,uintptr_t cmd,uint16_t *out,size_t begin,size_t n) {
    if(begin || n!=lab_path_length(item) || n>=capacity) { record_error(__LINE__); return; }
    for(size_t i=0;i<n;i++) out[i]=(unsigned char)item->value[i];
}
// The fixture roots and path components are ASCII. The file data may be UTF-8.
Item *lab_split_chars(const uint16_t *p,size_t n) {
    if(!n || n>=capacity || p[0]!='/') { record_error(__LINE__); return NULL; }
    components.count=1;
    components.items[0]="/";
    for(size_t i=1;i<n;i++) {
        if(!p[i] || p[i]>127) { record_error(__LINE__); return NULL; }
        components.value[i]=p[i]=='/'?0:(char)p[i];
        if(p[i]!='/' && p[i-1]=='/') {
            if(components.count==max_parts) { record_error(__LINE__); return NULL; }
            components.items[components.count++]=components.value+i;
        }
    }
    components.value[n]=0;
    return &components;
}
Item *lab_append(Item *a,uintptr_t cmd,Item *b) {
    if(a!=&components || b!=&lab_suffix || !a->refs || a->count+b->count>max_parts) {
        record_error(__LINE__);
        return NULL;
    }
    combined.count=a->count+b->count;
    for(unsigned i=0;i<combined.count;i++) combined.items[i]=i<a->count?a->items[i]:b->items[i-a->count];
    return &combined;
}
static int assemble(char *out,size_t limit,const Item *parts) {
    if(!parts->count || parts->count>max_parts || strcmp(parts->items[0],"/")) return 0;
    if(strlcpy(out,"/",limit)>=limit) return 0;
    for(unsigned i=1;i<parts->count;i++) {
        const char *part=parts->items[i];
        if(!part || !*part || !strcmp(part,".") || !strcmp(part,"..") || strchr(part,'/')) return 0;
        if(i>1 && strlcat(out,"/",limit)>=limit) return 0;
        if(strlcat(out,part,limit)>=limit) return 0;
    }
    return 1;
}
Item *lab_join_components(void *cls,uintptr_t cmd,Item *parts) {
    if(cls!=&lab_path_store || parts!=&combined || !parts->refs || parts->count!=6 ||
       !assemble(path.value,capacity,parts)) { record_error(__LINE__); return NULL; }
    joins++;
    return &path;
}
static int expected_path(void) {
    char expected[capacity];
    strlcpy(expected,library(),sizeof(expected));
    strlcat(expected,"/SpringBoard/SBLastRestoreIdentifier",sizeof(expected));
    return !strcmp(expected,path.value);
}

Item *lab_file_alloc(void *cls) {
    if(cls!=lab_text_class || file.refs) record_error(__LINE__);
    file.value[0]=0;
    return lab_phold(&file);
}
unsigned lab_is_url(Item *item) {
    if(item!=&path || !item->refs || !expected_path()) record_error(__LINE__);
    return 0;
}
static Item *failure(unsigned value) {
    if(code) record_error(__LINE__);
    code=value;
    return &error;
}
#ifdef LAB_SNAPSHOTS
static int copy_restore_bytes(const void *,size_t);
#endif
unsigned lab_path_bytes(void *cls,uintptr_t cmd,Item *item,long limit,void **out,size_t *length,
                        unsigned char *mapped,unsigned long options,unsigned char progress,Item **err) {
    if(cls!=lab_data_class || item!=&path || !expected_path() || limit!=0x7fffffffffffffffL ||
       *out || *length || *mapped || options || progress || !err || *err || pending) { record_error(__LINE__); return 0; }
    opens++;
    long fd=syscall6(SYS_open,(long)item->value,0,0,0,0,0);
    if(fd<0) {
        if(fd!=-2) record_error(__LINE__);
        *err=failure(260);
        return 0;
    }
    size=0;
    long n=0;
    while(size<sizeof(bytes)) {
        n=syscall6(SYS_read,fd,(long)(bytes+size),sizeof(bytes)-size,0,0,0);
        if(n==-4) continue;
        if(n<=0) break;
        size+=(size_t)n;
    }
    if(syscall6(SYS_close,fd,0,0,0,0,0)) record_error(__LINE__);
    else closes++;
    if(n<0 || size>=sizeof(bytes)) { record_error(__LINE__); return 0; }
#ifdef LAB_SNAPSHOTS
    CHECK(copy_restore_bytes(bytes,size));
#endif
    *length=size;
    *out=size?bytes:NULL;
    pending=size!=0;
    return 1;
}

Item *lab_file_empty(Item *obj) {
    if(obj!=&file || pending || size) record_error(__LINE__);
    return obj;
}
Item *lab_decode(Item *obj,uintptr_t cmd,void *p,size_t length,unsigned encoding,unsigned release) {
    if(obj!=&file || !pending || p!=bytes || length!=size || encoding!=4 || !release) {
        record_error(__LINE__);
        return NULL;
    }
    // On failure the relocated file initializer drops its receiver at word 70.
    if(!xv_utf8(bytes,(unsigned)length)) return NULL;
    memcpy(obj->value,bytes,length);
    obj->value[length]=0;
    pending=0;
    decoded++;
    return obj;
}
void lab_discard_bytes(void *p) {
    if(!pending || p!=bytes) record_error(__LINE__);
    pending=0;
}
Item *lab_encoding_error(unsigned value,Item *item,unsigned encoding) {
    if(value!=261 || item!=&path || encoding!=4 || pending) record_error(__LINE__);
    return failure(value);
}
Item *lab_domain(Item *obj) {
    if(obj!=&error || !obj->refs || !code) record_error(__LINE__);
    return &domain;
}
unsigned lab_domain_equal(Item *obj,uintptr_t cmd,Item *other) {
    if(obj!=&domain || other!=domain_key || !obj->refs) record_error(__LINE__);
    return !strcmp(obj->value,other->value);
}
long lab_code(Item *obj) {
    if(obj!=&error || !obj->refs) record_error(__LINE__);
    if(code==260) missing++;
    else if(code==261) invalid++;
    else record_error(__LINE__);
    return code;
}
Item *lab_path_log(void) { return &log_object; }
unsigned lab_log_disabled(Item *obj,unsigned type) {
    if(obj!=&log_object || !obj->refs) record_error(__LINE__);
    if(type==2 && code==260) debug_logs++;
    else if(type==16 && code==261) error_logs++;
    else record_error(__LINE__);
    return 0;
}
unsigned lab_file_matches(const char *previous,void *item) {
    comparisons++;
    if(item && (item!=&file || file.refs!=1)) record_error(__LINE__);
    if(!previous || !item || strcmp(previous,file.value)) return 0;
    matches++;
    return 1;
}
void lab_same_boot(void) {
    if(pass!=1) record_error(__LINE__);
    unchanged++;
}

#ifdef LAB_RESTORE
#include "restore_lab.h"
#endif
int lab_paths_setup(void) {
    lab_suffix.count=2;
    lab_suffix.items[0]="SpringBoard";
    lab_suffix.items[1]="SBLastRestoreIdentifier";
    lab_data_class=&data_type;
    domain_key=&domain;
    lab_domain_cell=&domain_key;
    strlcpy(domain.value,"NSCocoaErrorDomain",capacity);
    Item bad={0};
    bad.count=2;
    bad.items[0]="/";
    bad.items[1]="..";
    CHECK(!assemble(path.value,capacity,&bad));
    bad.items[1]="a/b";
    CHECK(!assemble(path.value,capacity,&bad));
    bad.items[1]="SpringBoard";
    CHECK(!assemble(path.value,4,&bad));
    return 1;
}
int lab_path_begin(unsigned i) {
    CHECK(i==pass && !errors && !pending);
#ifdef LAB_RESTORE
    CHECK(begin_cache());
#endif
    code=0;
    size=0;
    return 1;
}
int lab_path_result(unsigned i,void **frame) {
    Item *value=frame[64/8],*err=frame[144/8];
    unsigned same;
    memcpy(&same,(char *)frame+124,sizeof(same));
    CHECK(!errors && !pending);
    CHECK(i==pass && opens==i+1);
    CHECK(searches==opens && joins==opens);
    CHECK(lab_search_token==UINTPTR_MAX && initializations==1 && comparisons==opens);
    CHECK(frame[112/8]==&path && path.refs==1 && expected_path());
#ifdef LAB_SNAPSHOTS
    // The write path releases the original read error and replaces sp+144.
    CHECK(!err && !error.refs);
    err=frame[328/8];
#endif
    CHECK(frame[328/8]==err && code==(i==0?260:i==3?261:0));
    CHECK(same==(i==1) && matches==(i>=1) && unchanged==matches);
    if(code) {
        CHECK(!value && err==&error);
#ifndef LAB_SNAPSHOTS
        CHECK(err->refs==1);
#endif
        CHECK(missing==1 && debug_logs==1 && invalid==(i==3) && error_logs==invalid);
    } else {
        CHECK(!err && value==&file && value->refs==1);
        CHECK(!strcmp(value->value,i==1?"lab-restore":"lab-restore-\xc3\xa9\n"));
        CHECK(strlen(value->value)==size);
    }
    lab_pdrop(value);
#ifndef LAB_SNAPSHOTS
    lab_pdrop(err);
#endif
    lab_pdrop(&path);
    CHECK(!root.refs && !search.refs && !components.refs && !combined.refs && !path.refs);
    CHECK(!file.refs && !error.refs && !domain.refs && !log_object.refs && !errors);
    CHECK(closes==i && decoded==(i<3?i:2));
    pass++;
    return 1;
}
void lab_paths_report(void) {
    say("LIBKERNEL SB paths "); say_number(searches); say(" Library searches, ");
    say_number(joins); say(" component joins, "); say_number(initializations); say(" initialization\n");
    say("LIBKERNEL SB paths SBLastRestoreIdentifier "); say_number(opens); say(" opens, ");
    say_number(closes); say(" closes, "); say_number(decoded); say(" UTF-8 reads\n");
    say("LIBKERNEL SB paths Cocoa 260 missing "); say_number(missing);
    say(", 261 encoding "); say_number(invalid); say(", "); say_number(unchanged);
    say(" identifier and build match\n");
}
