// Included by restore_lab.h. Disposable defaults suites, snapshot directory
// and restore file. No system preferences or writable APFS handles are used.
unsigned char lab_flag_system,lab_flag_legacy;
static char manifest_type,controller_type,uuid_type,soft_type,sd_type,backup,yes;
void *lab_manifest_class,*lab_controller_class,*lab_uuid_class,*lab_soft_class,*lab_sd_class;
static void *backup_key;
void **lab_backup_cell,*lab_yes;
static Item snap_dir,snap_log,uuid_object,uuid_text,temp_root,basename_item,temp_base,temp_file,temp_url;
static char destination[capacity];
static unsigned purges,files_written,reopened,step;
static int active_fd=-1;
void lab_manager_drop(FileManager *o) {
    if(o!=lab_fm || manager_refs<=1) record_error(__LINE__);
    else manager_refs--;
}
Item *lab_snap_path(void *receiver) {
    if(receiver!=lab_manifest_class || pass<2 || snap_dir.refs) record_error(__LINE__);
    return &snap_dir;
}
Item *lab_snap_log(void) { return &snap_log; }
unsigned lab_snap_quiet(Item *o,unsigned level) {
    if(o!=&snap_log || o->refs!=1 || level) record_error(__LINE__);
    return 0;
}

// Keep these symbols visible for independent linked-literal verification.
const char lab_key18[]="SBShowVictoria";
const char lab_key21[]="SBHasAttemptedToSynchronizeCloudCriticalData";
const char lab_key25[]="com.apple.springboard.bkgndids";
const char lab_key29[]="SBCarrierDebuggingAlertVersion";
const char lab_key33[]="SBStackshotUIFeedback";
const char lab_key37[]="SBMostRecentFloatingApplicationState";
const char lab_key41[]="SBShouldShowAppLibraryOnBoardingAlert";
const char lab_key45[]="SBShouldShowAvocadoWidgetsOnBoardingAlert";
const char lab_key49[]="SBShouldShowPageHidingOnBoardingAlert";
const char lab_key53[]="SBHomeScreenPageHidingUIHasEverBeenShown";
const char lab_key57[]="SBShowInternalWidgets";
const char lab_key66[]="com.apple.chronod";
const char lab_key70[]="showInternalWidgets";
const char lab_key99[]="SBOrientationActuation";
const char lab_key130[]="com.apple.UIKit";
const char lab_key134[]="_UIDocumentPickerSettings";
static const char *obsolete[10];
static const char orientation[]="Test.SBOrientationActuation.direction";
static const char preserved_key[]="Test.SBOrientationAction.direction";
static struct {
    unsigned mask,widget,copied,picker,orientation,other,warnings;
} prefs;
static Item update,standard,suite,widget_value,representation;
static List keys;
static const char *suite_name;
static unsigned providers_created,alert_resets,migrations,transfers,orientations,pickers;
uintptr_t lab_soft_once;
int32_t lab_soft_offset;
#ifndef __arm64e__
extern void lab_soft_make(void *);
void lab_soft_once_f(uintptr_t *token,void *block) {
    if(token!=&lab_soft_once) record_error(__LINE__);
    dispatch_once_f(token,block,lab_soft_make);
}
#endif
Item *lab_soft_alloc(void *cls) {
    if(cls!=lab_soft_class || providers_created++) record_error(__LINE__);
    return &update;
}
void lab_soft_previous(void *obj,void *old) {
    if(obj!=&update || old) record_error(__LINE__);
}
static int sd_item(Item *o) {
    return o==&update || o==&standard || o==&suite || o==&widget_value || o==&representation;
}
Item *lab_sd_hold(Item *o) {
    if(o && (!sd_item(o) || o->refs)) { record_error(__LINE__); return NULL; }
    return lab_phold(o);
}
void lab_sd_drop(Item *o) {
    if(o && !sd_item(o)) { record_error(__LINE__); return; }
    lab_pdrop(o);
}
static void reset_warning(Item *o,unsigned v,unsigned bit) {
    if(o!=&update || o->refs!=1 || v || !(prefs.warnings&bit)) record_error(__LINE__);
    prefs.warnings&=~bit;
    alert_resets++;
}
void lab_seven(Item *o,uintptr_t cmd,unsigned v) { reset_warning(o,v,1); }
void lab_three(Item *o,uintptr_t cmd,unsigned v) { reset_warning(o,v,2); }
void lab_tomorrow(Item *o,uintptr_t cmd,unsigned v) { reset_warning(o,v,4); }
Item *lab_standard(void *cls) {
    if(cls!=lab_sd_class || prefs.warnings || pass==1) record_error(__LINE__);
    migrations++;
    return &standard;
}
void lab_remove_domain(Item *o,uintptr_t cmd,const char *name) {
    if(o!=&standard || name!=lab_key25 || !(prefs.mask&4)) record_error(__LINE__);
    prefs.mask&=~4u;
}
void lab_remove_key(Item *o,uintptr_t cmd,const char *name) {
    if(o==&standard && standard.refs==1) {
        for(unsigned i=0;i<10;i++) if(i!=2 && name==obsolete[i] && (prefs.mask&(1u<<i))) {
            prefs.mask&=~(1u<<i);
            return;
        }
        if(name==lab_key57 && prefs.widget && prefs.copied) { prefs.widget=0; return; }
        if(name==orientation && prefs.orientation) { prefs.orientation=0; orientations++; return; }
    }
    if(o==&suite && suite.refs==1 && suite_name==lab_key130 && name==lab_key134 && prefs.picker) {
        prefs.picker=0; pickers++; return;
    }
    record_error(__LINE__);
}
Item *lab_widget(Item *o,uintptr_t cmd,const char *name) {
    if(o!=&standard || name!=lab_key57 || prefs.mask) record_error(__LINE__);
    return prefs.widget?&widget_value:NULL;
}
Item *lab_suite_alloc(void *cls) {
    if(cls!=lab_sd_class || suite.refs) record_error(__LINE__);
    return lab_sd_hold(&suite);
}
Item *lab_suite_init(Item *o,uintptr_t cmd,const char *name) {
    if(o!=&suite || (name!=lab_key66 && name!=lab_key130)) record_error(__LINE__);
    suite_name=name;
    return o;
}
void lab_put_widget(Item *o,uintptr_t cmd,Item *v,const char *name) {
    if(o!=&suite || suite_name!=lab_key66 || v!=&widget_value || !v->refs || name!=lab_key70 ||
       !prefs.widget || prefs.copied) record_error(__LINE__);
    prefs.copied=prefs.widget;
    transfers++;
}
Item *lab_dictionary(Item *o) {
    if(o!=&standard || prefs.widget || prefs.mask) record_error(__LINE__);
    return &representation;
}
List *lab_keys(Item *o) {
    if(o!=&representation || o->refs!=1 || keys.refs) record_error(__LINE__);
    keys.count=0;
    if(prefs.orientation) keys.items[keys.count++]=orientation;
    if(prefs.other) keys.items[keys.count++]=preserved_key;
    keys.mutations++;
    return &keys;
}
List *lab_list_hold_keys(List *o) {
    if(o!=&keys || keys.refs++) record_error(__LINE__);
    return o;
}
void lab_list_drop_keys(List *o) {
    if(o!=&keys || keys.refs!=1) record_error(__LINE__);
    else keys.refs--;
}
unsigned lab_contains(const char *s,uintptr_t cmd,const char *part) {
    if((s!=orientation && s!=preserved_key) || part!=lab_key99) { record_error(__LINE__); return 0; }
    return strstr(s,part)!=NULL;
}

// The UUID source is deterministic. Temporary creation, write, unlink,
// rename, close and independent readback go through XNU in the guest.
extern unsigned lab_old_identifier(void *,const char *);
extern int lab_store_id(void *,const char *);
static const char restore_name[]="SBLastRestoreIdentifier";
Item *lab_uuid(void *cls) {
    if(cls!=lab_uuid_class || pass==1 || step) record_error(__LINE__);
    return &uuid_object;
}
Item *lab_uuid_text(Item *o) {
    if(o!=&uuid_object || o->refs!=1) record_error(__LINE__);
    strlcpy(uuid_text.value,"00000000-0000-4000-8000-000000000000",capacity);
    uuid_text.value[35]+=(char)pass;
    return &uuid_text;
}
size_t lab_uuid_length(Item *o) {
    if(o!=&uuid_text || o->refs!=1) { record_error(__LINE__); return 0; }
    return strlen(o->value);
}
unsigned lab_uuid_equal(Item *o,uintptr_t cmd,void *prior) {
    if(o!=&uuid_text) { record_error(__LINE__); return 1; }
    return lab_old_identifier(prior,o->value);
}
Item *lab_temp_root(void) { return &temp_root; }
Item *lab_last_component(Item *o) {
    if(o!=&path || !expected_path()) { record_error(__LINE__); return NULL; }
    const char *p=o->value;
    for(const char *s=p;*s;s++) if(*s=='/') p=s+1;
    if(strcmp(p,restore_name)) record_error(__LINE__);
    strlcpy(basename_item.value,p,capacity);
    return &basename_item;
}
Item *lab_temp_join(Item *dir,uintptr_t cmd,Item *part) {
    if(dir!=&temp_root || part!=&basename_item ||
       !component(temp_base.value,dir->value,part->value)) record_error(__LINE__);
    return &temp_base;
}
Item *lab_temp_create(Item *base,int *fd) {
    if(base!=&temp_base || !fd || *fd!=-1 || active_fd!=-1 || step ||
       strlcpy(temp_file.value,base->value,capacity)>=capacity ||
       strlcat(temp_file.value,".tmp",capacity)>=capacity || !scoped(temp_file.value)) {
        record_error(__LINE__); return NULL;
    }
    *fd=active_fd=(int)syscall6(SYS_open,(long)temp_file.value,O_WRONLY|0x200|0x800,0600,0,0,0);
    if(active_fd<0) { record_error(__LINE__); return NULL; }
    step=1;
    return &temp_file;
}
unsigned lab_temp_write(Item *o,uintptr_t cmd,Item *target,unsigned atomic,unsigned encoding,void **err) {
    if(o!=&uuid_text || target!=&temp_file || atomic || encoding!=4 || !err || *err ||
       step!=1 || active_fd<0 || strlen(o->value)!=36 ||
       syscall6(SYS_write,active_fd,(long)o->value,36,0,0,0)!=36) {
        record_error(__LINE__); return 0;
    }
    step=2;
    return 1;
}
Item *lab_temp_url(void *cls,uintptr_t cmd,Item *o,unsigned dir) {
    if(cls!=lab_url_class || o!=&temp_file || dir || step!=2) record_error(__LINE__);
    return &temp_url;
}
unsigned lab_exclude(Item *o,uintptr_t cmd,void *value,void *key_arg,void **err) {
    // Metadata only, there is no backup service in the lab.
    if(o!=&temp_url || value!=lab_yes || key_arg!=backup_key || !err || *err || step!=2) {
        record_error(__LINE__); return 0;
    }
    step=3;
    return 1;
}
int lab_snapshot_target(Item *o) { return o==&snap_dir || o==&path; }
unsigned lab_snapshot_remove(void *obj,Item *o,void **err) {
    if(obj!=&bridge) { record_error(__LINE__); return 0; }
    if(o==&snap_dir) {
        if(!err || *err || pass<2 || o->refs!=1 || !delete_marker_dir(o->value)) {
            record_error(__LINE__); return 0;
        }
        purges++;
        return 1;
    }
    if(o!=&path || !expected_path() || !scoped(destination) || err || step!=3) {
        record_error(__LINE__); return 0;
    }
    long rc=syscall6(10,(long)destination,0,0,0,0,0);
    if(rc!=(pass?0:-2)) record_error(__LINE__);
    step=4;
    return !rc;
}
unsigned lab_restore_move(void *obj,Item *src,Item *dst,unsigned opts,void *err) {
    if(obj!=&bridge || opts || !err || *(void **)err || src!=&temp_file || dst!=&path ||
       !expected_path() || step!=4 || !scoped(src->value) || !scoped(destination) ||
       !absent(destination) || syscall6(128,(long)src->value,(long)destination,0,0,0,0)) {
        record_error(__LINE__); return 0;
    }
    step=5;
    return 1;
}
void lab_write_restore(void *o,uintptr_t cmd,Item *value) {
    if(step!=5 || value!=&uuid_text || !lab_store_id(o,value->value)) record_error(__LINE__);
    files_written++;
    step=6;
}
void lab_temp_close(int fd) {
    if(step!=6 || active_fd<0 || fd!=active_fd || syscall6(SYS_close,fd,0,0,0,0,0))
        record_error(__LINE__);
    active_fd=-1;
    step=7;
}
static int seed_snapshots(void) {
    lab_manifest_class=&manifest_type;
    lab_controller_class=&controller_type;
    lab_uuid_class=&uuid_type;
    lab_soft_class=&soft_type;
    lab_sd_class=&sd_type;
    lab_soft_offset=280;
    backup_key=&backup;
    lab_backup_cell=&backup_key;
    lab_yes=&yes;
    lab_flag_system=lab_flag_legacy=0;
    step=0;
    prefs.mask=1023;
    prefs.widget=pass==0?0:1;
    prefs.copied=0;
    prefs.picker=prefs.other=prefs.orientation=1;
    prefs.warnings=7;
    obsolete[0]=lab_key18;
    obsolete[1]=lab_key21;
    obsolete[2]=lab_key25;
    obsolete[3]=lab_key29;
    obsolete[4]=lab_key33;
    obsolete[5]=lab_key37;
    obsolete[6]=lab_key41;
    obsolete[7]=lab_key45;
    obsolete[8]=lab_key49;
    obsolete[9]=lab_key53;
    CHECK(component(snap_dir.value,sb_dir.value,"Snapshots") && make_dir(snap_dir.value));
    CHECK(marker(snap_dir.value,leaf,1) && marker(sb_dir.value,"KeepSnapshots",1));
    CHECK(component(temp_root.value,sb_dir.value,"Temp") && make_dir(temp_root.value));
    CHECK(component(destination,sb_dir.value,restore_name) && absent(destination));
    return 1;
}
static int copy_restore_bytes(const void *data,size_t n) {
    CHECK(scoped(destination) && pass!=0);
    long fd=syscall6(SYS_open,(long)destination,O_WRONLY|0x200|0x800,0600,0,0,0);
    CHECK(fd>=0);
    long count=syscall6(SYS_write,fd,(long)data,n,0,0,0);
    CHECK(!syscall6(SYS_close,fd,0,0,0,0,0) && count==(long)n);
    return 1;
}
static int snapshot_result(unsigned i,unsigned ran) {
    Item *installed=NULL;
    memcpy(&installed,(char *)lab_local_object+lab_soft_offset,sizeof(installed));
    CHECK(installed==&update && providers_created==1 && lab_soft_once==UINTPTR_MAX);
    CHECK(!errors && active_fd==-1 && !snap_dir.refs && !snap_log.refs && !update.refs && !keys.refs);
    CHECK(!standard.refs && !suite.refs && !widget_value.refs && !representation.refs);
    CHECK(!temp_root.refs && !temp_url.refs && !temp_file.refs && !temp_base.refs && !basename_item.refs);
    CHECK(!uuid_object.refs && !uuid_text.refs && lab_flag_system==(i>=2) && lab_flag_legacy==(i==2));
    CHECK(purges==(i<2?0:i-1) && marker(sb_dir.value,"KeepSnapshots",0));
    CHECK(i>=2?absent(snap_dir.value):marker(snap_dir.value,leaf,0));
    CHECK(migrations==ran && pickers==ran && orientations==ran && alert_resets==3*ran);
    CHECK(transfers==purges && prefs.copied==(i>=2) && prefs.other && prefs.widget==(i==1));
    CHECK(prefs.mask==(i==1?1023:0) && prefs.warnings==(i==1?7:0));
    CHECK(prefs.orientation==(i==1) && prefs.picker==(i==1));
    CHECK(step==(i==1?0:7) && files_written==ran);
    long fd=syscall6(SYS_open,(long)destination,0,0,0,0,0);
    CHECK(fd>=0);
    char value[40];
    long n=syscall6(SYS_read,fd,(long)value,sizeof(value),0,0,0);
    CHECK(!syscall6(SYS_close,fd,0,0,0,0,0));
    if(i==1) CHECK(n==11 && !memcmp(value,"lab-restore",11));
    else {
        CHECK(n==36 && !memcmp(value,uuid_text.value,36) && absent(temp_file.value));
        reopened++;
    }
    if(i==3) {
        installed=NULL;
        memcpy((char *)lab_local_object+lab_soft_offset,&installed,sizeof(installed));
    }
    return 1;
}
void lab_snap_report(void) {
    say("LIBKERNEL SB snapshots "); say_number(purges); say(" system purges, 1 legacy flag, 4 threshold comparisons\n");
    say("LIBKERNEL SB snapshots software slot 280, "); say_number(providers_created);
    say(" provider, "); say_number(alert_resets); say(" alerts reset, "); say_number(migrations); say(" migrations\n");
    say("LIBKERNEL SB snapshots "); say_number(transfers); say(" widget transfers, "); say_number(orientations);
    say(" orientation keys removed, "); say_number(pickers); say(" UIKit resets\n");
    say("LIBKERNEL SB snapshots "); say_number(files_written); say(" build and restore writes, ");
    say_number(reopened); say(" files reopened, 1 matching boot untouched\n");
}
