// Narrow, process-local providers for the relocated 24A446 startup routines.
// Objects with Apple ivar layouts use a separate reference count after byte 48.
#include "init.h"
#include "objc_runtime.h"
#include "byte_strings.h"
#define CHECK(e) do { if(!(e)) { say("LIBKERNEL version failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern void dispatch_once_f(uintptr_t *,void *,void (*)(void *));
extern void lab_register_boot(WordMethod,WordMethod);
extern Counter *lab_local_object,*lab_boot_getter(void *,const char *);
extern void lab_make_boot(void *),lab_bind_boot(void *),lab_version_make(void *);
extern const char lab_init_name[];

#ifdef LAB_SNAPSHOTS
// Include the terminating byte of a canonical UUID string.
enum { text_capacity=37, text_slots=48 };
#else
enum { text_capacity=32, text_slots=32 };
#endif
typedef struct { unsigned refs; char value[text_capacity]; } Text;
typedef struct {
    void *isa;
    Text *representation;
    long major;
    Text *letter;
    long minor;
    Text *suffix;
    unsigned refs;
} Build;
_Static_assert(__builtin_offsetof(Build,refs)==48,"SBFBuildVersion instance size");
extern void lab_build_destroy(Build *);
extern Text *lab_vstringRepresentation(Build *),*lab_vmajorBuildLetterString(Build *),*lab_vminorBuildLetterString(Build *);
extern long lab_vmajorBuildNumber(Build *),lab_vminorBuildNumber(Build *);
extern long lab_build_compare(Build *,const char *,Build *,unsigned);

static unsigned errors,pass,allocs,destroyed,comparisons;
static Text strings[text_slots],letters;
static Build builds[2];
#ifdef LAB_RESTORE
static Build threshold_build;
Text lab_threshold={0,"14A9999"};
#ifdef LAB_SNAPSHOTS
#define OLD_VERSION "12Z99"
#define OLD_MAJOR 12
#else
#define OLD_VERSION "13Z99"
#define OLD_MAJOR 13
#endif
#else
#define OLD_VERSION "23Z99"
#define OLD_MAJOR 23
#endif
static int is_build(void *obj) {
#ifdef LAB_RESTORE
    if(obj==&threshold_build) return 1;
#endif
    return obj==&builds[0] || obj==&builds[1];
}
static unsigned used;
Text lab_empty_string;
static char build_type,charset_type,text_type;
void *lab_build_class,*lab_charset_class,*lab_text_class;

static Text *slice(const char *p,size_t n) {
    if(!p || n>=sizeof(strings[0].value) || used>=text_slots) { errors++; return NULL; }
    Text *s=&strings[used++];
    memcpy(s->value,p,n);
    s->value[n]=0;
    return s;
}
static Text *text(const char *p) { return p?slice(p,strlen(p)):NULL; }
static unsigned *count(void *obj) {
    if(is_build(obj)) return &((Build *)obj)->refs;
    return &((Text *)obj)->refs;
}
void *lab_vhold(void *obj) {
    if(obj) ++*count(obj);
    return obj;
}
void lab_vdrop(void *obj) {
    if(!obj) return;
    unsigned *n=count(obj);
    if(!*n) { errors++; return; }
    if(--*n==0 && is_build(obj)) {
        lab_build_destroy(obj);
#ifdef LAB_RESTORE
        if(obj==&threshold_build) return;
#endif
        destroyed++;
    }
}
void lab_vclear(Text **slot,void *value) {
    if(value) errors++;
    lab_vdrop(*slot);
    *slot=NULL;
}
Build *lab_build_alloc(void *cls) {
    Build *b=&builds[allocs%2];
    if(cls!=lab_build_class || b->refs) { errors++; return NULL; }
    allocs++;
    b->isa=cls;
    b->refs=1;
    return b;
}
Build *lab_build_super(void **pair,const char *cmd) {
    Build *b=pair[0];
    if(!b || b->isa!=lab_build_class || pair[1]!=b->isa || cmd!=lab_init_name) errors++;
    return b;
}
// NSString selectors used by initWithString: on ASCII build labels.
Text *lab_vletterCharacterSet(void *cls) {
    if(cls!=lab_charset_class) errors++;
    return &letters;
}
typedef struct { long start,length; } Range;
static int fold(int c) { return c>='A' && c<='Z'?c+32:c; }
Range lab_vrangeOfCharacterFromSet(Text *s,uintptr_t cmd,Text *set) {
    if(set!=&letters) errors++;
    if(s) for(long i=0;s->value[i];i++) {
        int c=fold(s->value[i]);
        if(c>='a' && c<='z') return (Range){i,1};
    }
    return (Range){0x7fffffffffffffffL,0};
}
size_t lab_vlength(Text *s) { return s?strlen(s->value):0; }
Text *lab_vcopy(Text *s) { return lab_vhold(s); }
Text *lab_vsubstringWithRange(Text *s,uintptr_t cmd,size_t start,size_t length) {
    size_t n=lab_vlength(s);
    if(!s || start>n || length>n-start) { errors++; return NULL; }
    return slice(s->value+start,length);
}
Text *lab_vsubstringToIndex(Text *s,uintptr_t cmd,size_t end) {
    return lab_vsubstringWithRange(s,cmd,0,end);
}
Text *lab_vsubstringFromIndex(Text *s,uintptr_t cmd,size_t start) {
    return lab_vsubstringWithRange(s,cmd,start,lab_vlength(s)-start);
}
long lab_vintegerValue(Text *s) {
    long n=0;
    if(s) for(const char *p=s->value;*p>='0' && *p<='9';p++) {
        int digit=*p-'0';
        if(n>(0x7fffffffffffffffL-digit)/10) { errors++; return 0; }
        n=n*10+digit;
    }
    return n;
}
long lab_vcaseInsensitiveCompare(Text *a,uintptr_t cmd,Text *b) {
    if(!a || !b) { errors++; return 0; }
    for(unsigned i=0;;i++) {
        int x=fold(a->value[i]),y=fold(b->value[i]);
        if(x!=y) return x<y?-1:1;
        if(!x) return 0;
    }
}

// The cached dictionary owns its fields for the lifetime of this client.
// Materialize only the three scalar strings from the hash-checked XML.
const char lab_version_path[]="/System/Library/CoreServices/SystemVersion.plist";
static const char *xml,*build_key;
const char **lab_build_key_cell;
static struct { unsigned refs; Text product,version,build; } dictionary;
void *lab_version_dict;
uintptr_t lab_version_token;
char lab_version_block;
static unsigned loads,copies,lookups,paths;
void lab_version_once(uintptr_t *token,void *block) {
    if(token!=&lab_version_token || block!=&lab_version_block || loads) errors++;
    dispatch_once_f(token,block,lab_version_make);
}
const char *lab_path_copy(void *allocator,const char *path) {
    if(allocator || path!=lab_version_path || paths++) errors++;
    return path;
}
void lab_path_drop(const char *path) {
    if(path!=lab_version_path || paths!=1) errors++;
    paths=0;
}
static int read_field(const char *data,const char *key,Text *out) {
    const char *p=strstr(data,key);
    if(!p || strstr(p+1,key)) return 0;
    p+=strlen(key);
    while(*p=='\t' || *p==' ' || *p=='\n' || *p=='\r') p++;
    if(strncmp(p,"<string>",8)) return 0;
    p+=8;
    const char *end=strchr(p,'<');
    if(!end || end==p || strncmp(end,"</string>",9) || (size_t)(end-p)>=sizeof(out->value)) return 0;
    memcpy(out->value,p,end-p);
    out->value[end-p]=0;
    out->refs=1;
    return 1;
}
void *lab_read_version(const char *path) {
    if(path!=lab_version_path || paths!=1 || loads++ ||
       !read_field(xml,"<key>ProductName</key>",&dictionary.product) ||
       !read_field(xml,"<key>ProductVersion</key>",&dictionary.version) ||
       !read_field(xml,"<key>ProductBuildVersion</key>",&dictionary.build)) { errors++; return NULL; }
    dictionary.refs=1;
    return &dictionary;
}
void *lab_version_retain(void *dict) {
    if(dict!=&dictionary || dictionary.refs!=1) errors++;
    copies++;
    dictionary.refs++;
    return dict;
}
Text *lab_version_lookup(void *dict,uintptr_t cmd,const char *key) {
    if(dict!=&dictionary || dictionary.refs!=2 || !key || strcmp(key,"ProductBuildVersion")) return NULL;
    lookups++;
    return &dictionary.build;
}

// Only the first two SBBootDefaults bindings participate in this checkpoint.
const char lab_previous_prop[]="lastSystemBuildVersion",lab_previous_key[]="SBLastSystemVersion";
const char lab_restore_prop[]="lastRestoreIdentifier",lab_restore_key[]="SBLastRestoreIdentifier";
ClassRecord *lab_boot_class;
uintptr_t lab_boot_once;
int32_t lab_boot_offset;
static Counter *weak_boot;
static unsigned bindings,gets,previous_reads,restore_reads;
static struct { char property[32]; const char *key; } registry[2];
static const char *previous,*restore;
Text *lab_property(void *cls,uintptr_t cmd,const char *name) {
    if(cls!=lab_text_class) errors++;
    return text(name);
}
void lab_bind_key(void *self,uintptr_t cmd,Text *property,const char *key,void *value,unsigned flags) {
    if(self!=weak_boot || bindings>=2 || !property || property->refs!=1 || value || flags!=1 ||
       strcmp(property->value,bindings?lab_restore_prop:lab_previous_prop) ||
       strcmp(key,bindings?lab_restore_key:lab_previous_key)) { errors++; return; }
    strlcpy(registry[bindings].property,property->value,sizeof(registry[0].property));
    registry[bindings++].key=key;
}
Counter *lab_boot_alloc(ClassRecord *cls) {
    if(cls!=lab_boot_class || weak_boot) { errors++; return NULL; }
    Counter *obj=objc_alloc_init(cls);
    objc_storeWeak(&weak_boot,obj);
    lab_bind_boot(obj);
    return obj;
}
#ifndef __arm64e__
void lab_boot_once_f(uintptr_t *token,void *block) {
    if(token!=&lab_boot_once) errors++;
    dispatch_once_f(token,block,lab_make_boot);
}
#endif
static uintptr_t boot(void *obj,const char *cmd,uintptr_t arg) {
    if(!obj || obj!=lab_local_object) { errors++; return 0; }
    Counter *result=lab_boot_getter(obj,cmd),*slot=NULL;
    memcpy(&slot,(char *)obj+56,sizeof(slot));
    if(!result || result!=weak_boot || slot!=result || result->isa!=lab_boot_class) errors++;
    gets++;
    return (uintptr_t)result;
}
static uintptr_t saved_value(void *obj,const char *cmd,uintptr_t arg) {
    if(obj==weak_boot && obj) for(unsigned i=0;i<bindings;i++) {
        if(strcmp(cmd,registry[i].property)) continue;
        if(!strcmp(registry[i].key,lab_previous_key)) { previous_reads++; return (uintptr_t)text(previous); }
        if(!strcmp(registry[i].key,lab_restore_key)) { restore_reads++; return (uintptr_t)text(restore); }
    }
    errors++;
    return 0;
}
uintptr_t lab_send_boot(void *obj) { return objc_msgSend(obj,"bootDefaults",0); }
uintptr_t lab_send_previous(void *obj) { return objc_msgSend(obj,lab_previous_prop,0); }
uintptr_t lab_send_restore(void *obj) { return objc_msgSend(obj,lab_restore_prop,0); }

int lab_version_setup(const char *plist) {
    lab_register_boot(boot,saved_value);
    lab_boot_class=objc_getClass("SBBootDefaults");
    lab_boot_offset=56;
    lab_build_class=&build_type;
    lab_text_class=&text_type;
    lab_charset_class=&charset_type;
    build_key="ProductBuildVersion";
    lab_build_key_cell=&build_key;
    xml=plist;
    Text scratch;
    CHECK(!read_field(xml,"<key>Missing</key>",&scratch));
    CHECK(!read_field("<key>X</key><string>bad","<key>X</key>",&scratch));
    CHECK(!read_field("<key>X</key><string>A</string><key>X</key>","<key>X</key>",&scratch));
    CHECK(lab_boot_class && class_getInstanceSize(lab_boot_class)==48);
    CHECK(class_respondsToSelector(lab_boot_class,lab_previous_prop));
    CHECK(class_respondsToSelector(lab_boot_class,lab_restore_prop));
    CHECK(!class_respondsToSelector(lab_boot_class,"setLastRestoreIdentifier:"));
    return 1;
}
#ifdef LAB_PATHS
extern int lab_path_begin(unsigned),lab_path_result(unsigned,void **);
void *lab_version_class(Build *b) { return b?b->isa:NULL; }
unsigned lab_version_kind(Build *b,void *cls) {
    return b && cls==lab_build_class && b->isa==cls;
}
unsigned lab_letter_equal(Text *a,uintptr_t cmd,Text *b) {
    return a && b && !strcmp(a->value,b->value);
}
unsigned lab_restore_equal(Text *a,uintptr_t cmd,void *file) {
    extern unsigned lab_file_matches(const char *,void *);
    return lab_file_matches(a?a->value:NULL,file);
}
#endif
int lab_version_begin(unsigned i) {
    CHECK(!errors && i==pass && i<4);
    if(i) CHECK(weak_boot && lab_retain_count(weak_boot)==1);
    previous=i==0?NULL:i==1?"24A446":i==2?OLD_VERSION:"24A446b";
#ifdef LAB_PATHS
    CHECK(lab_path_begin(i));
    restore=i?"lab-restore":NULL;
#else
    restore=i>=2?"lab-restore":NULL;
#endif
    used=0;
    return 1;
}
static int matches(Text *s,const char *value) { return value?s && !strcmp(s->value,value):!s; }
static int parsed(Build *b,const char *label,long major,const char *letter,long minor,const char *suffix) {
    return b && b->refs==1 && matches(lab_vstringRepresentation(b),label) &&
           lab_vmajorBuildNumber(b)==major && matches(lab_vmajorBuildLetterString(b),letter) &&
           lab_vminorBuildNumber(b)==minor && matches(lab_vminorBuildLetterString(b),suffix);
}
#ifdef LAB_RESTORE
extern long lab_compare_threshold(Build *,const char *,Text *,unsigned);
extern int lab_sweep_result(unsigned,void **);
Build *lab_threshold_alloc(void *cls) {
    if(cls!=lab_build_class || threshold_build.refs) errors++;
    threshold_build.isa=cls;
    threshold_build.refs=1;
    return &threshold_build;
}
long lab_compare_previous(Build *obj,uintptr_t cmd,Text *label,unsigned precision) {
    if(label!=&lab_threshold || precision!=2) errors++;
    // A message to nil returns zero on first boot.
    return obj?lab_compare_threshold(obj,"compareBuildVersionString:withPrecision:",label,precision):0;
}
#endif
#ifdef LAB_WALLPAPER
long lab_wall_compare(Build *lhs,uintptr_t cmd,Build *rhs,unsigned precision) {
    if(precision!=1 || !rhs) errors++;
    return lhs?lab_build_compare(lhs,"compareBuildVersion:withPrecision:",rhs,precision):0;
}
#endif
#ifdef LAB_SNAPSHOTS
Text lab_first_floor={0,"13A297"},lab_second_floor={0,"17A370"};
static unsigned floors,build_writes;
long lab_major_compare(Build *lhs,uintptr_t cmd,Build *rhs,unsigned precision) {
    if(!lhs || !rhs || precision) { errors++; return 0; }
    return lab_build_compare(lhs,"compareBuildVersion:withPrecision:",rhs,precision);
}
long lab_snap_compare(Build *lhs,uintptr_t cmd,Text *label,unsigned precision) {
    if(!lhs || label!=(floors%2?&lab_second_floor:&lab_first_floor) || precision!=2) {
        errors++; return 0;
    }
    floors++;
    long result=lab_compare_threshold(lhs,"compareBuildVersionString:withPrecision:",label,precision);
    if((result<0)!=(pass==2)) errors++;
    return result;
}
unsigned lab_old_identifier(void *prior,const char *candidate) {
    Text *s=prior;
    if(!matches(s,restore)) errors++;
    return s && !strcmp(s->value,candidate);
}
// Keep the initial inputs intact for the parser assertions. Write through
// separate backing values, then read both keys via the registered selectors.
static char saved_build[32],saved_restore[text_capacity];
void lab_write_build(void *obj,uintptr_t cmd,Text *label) {
    if(obj!=weak_boot || !matches(label,"24A446") || pass==1) { errors++; return; }
    build_writes++;
    strlcpy(saved_build,label->value,sizeof(saved_build));
}
int lab_store_id(void *obj,const char *label) {
    if(obj!=weak_boot || pass==1 || strlen(label)!=36) return 0;
    return strlcpy(saved_restore,label,sizeof(saved_restore))==36;
}
static int check_settings(unsigned i) {
    CHECK(!lab_first_floor.refs && !lab_second_floor.refs);
    CHECK(floors==(i<2?0:(i-1)*2) && build_writes==i+1-(i>=1));
    if(i!=1) {
        // Exercise the same dynamic getters on the newly written values.
        previous=saved_build;
        restore=saved_restore;
        Text *a=(Text *)lab_send_previous(weak_boot),*b=(Text *)lab_send_restore(weak_boot);
        char expected[]="00000000-0000-4000-8000-000000000000";
        expected[35]+=(char)i;
        CHECK(matches(a,"24A446") && matches(b,expected));
        saved_restore[0]=saved_build[0]=0;
    }
    return 1;
}
#endif
int lab_version_result(unsigned i,void **frame) {
    Counter *provider=frame[104/8];
    Build *now=frame[160/8],*old=frame[152/8];
    Text *identifier=frame[168/8];
    unsigned expected_reads=gets;
#ifdef LAB_SNAPSHOTS
    expected_reads+=i-(i>=2);
#endif
    CHECK(i==pass && !errors && gets==i+1 && previous_reads==expected_reads && restore_reads==expected_reads);
    CHECK(lab_boot_once==UINTPTR_MAX && bindings==2 && weak_boot && weak_boot==provider);
    CHECK(lab_retain_count(provider)==3 && matches(identifier,restore));
    CHECK(lab_version_token==UINTPTR_MAX && frame[72/8]==&dictionary && lab_version_dict==&dictionary);
    CHECK(loads==1 && !paths && copies==gets && lookups==gets && dictionary.refs==2);
    CHECK(matches(&dictionary.product,"iPhone OS") && matches(&dictionary.version,"27.0.1"));
    CHECK(matches(&dictionary.build,"24A446") && !lab_version_lookup(&dictionary,0,"ProductVersion"));
#ifdef LAB_RESTORE
    CHECK(lab_sweep_result(i,frame));
    CHECK(!threshold_build.refs && !lab_threshold.refs);
    if(i!=1) {
        CHECK(frame[128/8]==old && frame[136/8]==now);
#ifndef LAB_SNAPSHOTS
        lab_vdrop(old);
        lab_vdrop(now);
#endif
    }
#endif
    CHECK(parsed(now,"24A446",24,"A",446,""));
    if(!previous) CHECK(!old);
    else {
        CHECK(parsed(old,previous,i==2?OLD_MAJOR:24,i==2?"Z":"A",i==2?99:446,i==3?"b":""));
        for(unsigned precision=0;precision<=2;precision++) {
            long result=lab_build_compare(now,"compareBuildVersion:withPrecision:",old,precision);
            CHECK(result==(i==2?1:i==3 && precision==2?-1:0));
            comparisons++;
        }
    }
#ifdef LAB_PATHS
    CHECK(lab_path_result(i,frame));
#ifdef LAB_SNAPSHOTS
    CHECK(check_settings(i));
#endif
#endif
    lab_vdrop(now);
    lab_vdrop(old);
    lab_vdrop(identifier);
    dictionary.refs--;
    objc_release(provider);
    CHECK(!errors && destroyed==allocs && allocs==2*gets && dictionary.build.refs==1);
    CHECK(!lab_empty_string.refs && !letters.refs);
    for(unsigned j=0;j<used;j++) CHECK(!strings[j].refs);
    pass++;
    return 1;
}
int lab_version_finish(void) {
    CHECK(!errors && pass==4 && comparisons==9 && lab_retain_count(weak_boot)==1);
    Counter *empty=NULL;
    memcpy((char *)lab_local_object+lab_boot_offset,&empty,sizeof(empty));
    objc_release(weak_boot);
    CHECK(!weak_boot && dictionary.refs==1);
    return 1;
}
void lab_version_report(void) {
    say("LIBKERNEL SB version SBBootDefaults slot "); say_number(lab_boot_offset);
    say(", "); say_number(bindings); say(" bindings, "); say_number(previous_reads);
    say(" build reads, "); say_number(restore_reads); say(" restore reads\n");
    say("LIBKERNEL SB version "); say(dictionary.product.value); say(" "); say(dictionary.version.value);
    say(" build "); say(dictionary.build.value); say(", "); say_number(loads); say(" plist load, ");
    say_number(copies); say(" copies\nLIBKERNEL SB version SBFBuildVersion "); say_number(allocs);
    say(" startup parses, "); say_number(comparisons); say(" comparisons, ");
    say_number(destroyed); say(" destroyed\n");
}
