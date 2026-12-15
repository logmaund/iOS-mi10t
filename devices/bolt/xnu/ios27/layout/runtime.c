// Linked into each project interpreter. Cache contents remain read-only
// and never supply callable targets. All offsets are checked in the guest.
#include "init.h"
static long console_fd;
static void log_line(const char *s,unsigned n) {
    if(syscall6(SYS_write,console_fd,(long)s,n,0,0,0)!=n)
        syscall6(SYS_exit,161,0,0,0,0,0);
}
#include "../cache/cache.c"
#include "dependencies.h"

#ifdef APPLE_INIT
#include "libkernel/cache_check.h"
#ifdef LAB_FRAMEWORKS
#include "frameworks.h"
#ifdef LAB_TAGGED
#include "cache_classes.h"
#ifdef LAB_METHODS
#include "method_index.h"
#ifdef LAB_IVARS
#include "ivar_index.h"
#ifdef LAB_PROPERTIES
#include "property_index.h"
#endif
#endif
#endif
#endif
#endif
#ifdef LAB_COLOUR_STORE
// Supply only these read-only instruction ranges to the guest model.
// There is no native call into the cache or write to a cache address.
const U *lab_colour_slice(unsigned drawing) {
    Q addr=drawing?0x1849171e4ULL:0x1848d92a4ULL;
    Q length=drawing?32:12;
    Q expected=drawing?0x4b606c5d42739f02ULL:0xfacc1bc78450e256ULL;
    const U *bytes=view_at(addr,length);
    return bytes && mix(FNV_SEED,bytes,length)==expected?bytes:0;
}
#endif
#ifdef LAB_ANIMATION_REGISTRY
// Metadata and code are always borrowed from the original read-only mapping.
const U *lab_animation_range(Q address) {
    for(unsigned i=0;i<sizeof(animation_ranges)/sizeof(animation_ranges[0]);i++) {
        if(animation_ranges[i][0]!=address) continue;
        Q length=animation_ranges[i][1];
        const U *bytes=view_at(address,length);
        return bytes && mix(FNV_SEED,bytes,length)==animation_ranges[i][2]?bytes:0;
    }
    return 0;
}
#endif
int apple_begin(void);
int apple_fork_check(void);
int apple_intact(void);
#ifdef APPLE_CALLBACKS
int run_callbacks(void);
int callbacks_intact(void);
#ifdef APPLE_LIBS
int finish_libraries(void);
#endif
#endif
#endif

#ifdef LAB_DEFAULTS
static int defaults_setup(void) {
    extern int lab_defaults_setup(const char *,const char *,const char *,int,_Bool);
    for(W i=0;i<sizeof(defaults_ranges)/sizeof(defaults_ranges[0]);i++) {
        const Q *row=defaults_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#ifdef LAB_PRIORITY
    for(W i=0;i<sizeof(priority_ranges)/sizeof(priority_ranges[0]);i++) {
        const Q *row=priority_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_USERS
    extern int lab_user_setup(const char **);
    for(W i=0;i<sizeof(user_ranges)/sizeof(user_ranges[0]);i++) {
        const Q *row=user_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
    const char *fields[4];
    for(W i=0;i<4;i++) {
        fields[i]=field_string(user_fields[i],96);
        MUST(fields[i]);
    }
    MUST(lab_user_setup(fields));
#endif
#ifdef LAB_BUTTONS
    for(W i=0;i<sizeof(buttons_ranges)/sizeof(buttons_ranges[0]);i++) {
        const Q *row=buttons_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_RESTART
    for(W i=0;i<sizeof(restart_ranges)/sizeof(restart_ranges[0]);i++) {
        const Q *row=restart_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_APPEARANCE
    for(W i=0;i<sizeof(appearance_ranges)/sizeof(appearance_ranges[0]);i++) {
        const Q *row=appearance_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_PREFERENCES
    for(W i=0;i<sizeof(preferences_ranges)/sizeof(preferences_ranges[0]);i++) {
        const Q *row=preferences_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_POLICY
    for(W i=0;i<sizeof(policy_ranges)/sizeof(policy_ranges[0]);i++) {
        const Q *row=policy_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_ALERTS
    for(W i=0;i<sizeof(alerts_ranges)/sizeof(alerts_ranges[0]);i++) {
        const Q *row=alerts_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_NOTIFICATION_CENTER
    for(W i=0;i<sizeof(notification_center_ranges)/sizeof(notification_center_ranges[0]);i++) {
        const Q *row=notification_center_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_SPLASH
    for(W i=0;i<sizeof(splash_ranges)/sizeof(splash_ranges[0]);i++) {
        const Q *row=splash_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_CONTROLLER
    for(W i=0;i<sizeof(controller_ranges)/sizeof(controller_ranges[0]);i++) {
        const Q *row=controller_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_COMPOSITION
#ifdef LAB_TEARDOWN
    // Read the next two operands from the mapped cache. Neither is messaged.
    extern const U *lab_hash_receiver,*lab_colour_name;
    extern const U **lab_colour_slot;
    const U *hash_ref=view_at(0x1e00f3848ULL,8),*colour_ref=view_at(0x1e00e71f0ULL,8);
    MUST(hash_ref && colour_ref && class_target(hash_ref)==0x1e6ef91b0ULL &&
         class_target(colour_ref)==0x1e05a2578ULL);
    const U *colour=view_at(class_target(colour_ref),8);
    MUST(colour && class_target(colour)==0x1e8feacb8ULL);
    lab_hash_receiver=view_at(class_target(hash_ref),40);
    lab_colour_name=view_at(class_target(colour),32);
    lab_colour_slot=&lab_colour_name;
    MUST(lab_hash_receiver && lab_colour_name && lab_hash_receiver!=lab_colour_name);
#endif
    for(W i=0;i<sizeof(composition_ranges)/sizeof(composition_ranges[0]);i++) {
        const Q *row=composition_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_WORKSPACE
    for(W i=0;i<sizeof(workspace_ranges)/sizeof(workspace_ranges[0]);i++) {
        const Q *row=workspace_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_EVENTS
    for(W i=0;i<sizeof(event_ranges)/sizeof(event_ranges[0]);i++) {
        const Q *row=event_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_UIKIT
    for(W i=0;i<sizeof(uikit_ranges)/sizeof(uikit_ranges[0]);i++) {
        const Q *row=uikit_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_CHRONO
    for(W i=0;i<sizeof(chrono_ranges)/sizeof(chrono_ranges[0]);i++) {
        const Q *row=chrono_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_SNAPSHOTS
    for(W i=0;i<sizeof(snapshot_ranges)/sizeof(snapshot_ranges[0]);i++) {
        const Q *row=snapshot_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_WALLPAPER
    for(W i=0;i<sizeof(wallpaper_ranges)/sizeof(wallpaper_ranges[0]);i++) {
        const Q *row=wallpaper_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_MIGRATION
    for(W i=0;i<sizeof(migration_ranges)/sizeof(migration_ranges[0]);i++) {
        const Q *row=migration_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_RESTORE
    extern int lab_sweep_setup(void);
    for(W i=0;i<sizeof(restore_ranges)/sizeof(restore_ranges[0]);i++) {
        const Q *row=restore_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
    MUST(lab_sweep_setup());
#endif
#ifdef LAB_PATHS
    extern int lab_paths_setup(void);
    for(W i=0;i<sizeof(path_ranges)/sizeof(path_ranges[0]);i++) {
        const Q *row=path_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
    MUST(lab_paths_setup());
#endif
#ifdef LAB_VERSION
    extern int lab_version_setup(const char *);
    for(W i=0;i<sizeof(version_ranges)/sizeof(version_ranges[0]);i++) {
        const Q *row=version_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
    MUST(lab_version_setup(version_plist));
#endif
#ifdef LAB_LANGUAGE
    extern int lab_language_setup(void);
    for(W i=0;i<sizeof(language_ranges)/sizeof(language_ranges[0]);i++) {
        const Q *row=language_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
    MUST(lab_language_setup());
#endif
#ifdef LAB_SQLITE
    for(W i=0;i<sizeof(sqlite_ranges)/sizeof(sqlite_ranges[0]);i++) {
        const Q *row=sqlite_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
#ifdef LAB_IO
    for(W i=0;i<sizeof(io_ranges)/sizeof(io_ranges[0]);i++) {
        const Q *row=io_ranges[i];
        const U *bytes=view_at(row[0],row[1]);
        MUST(bytes && mix(FNV_SEED,bytes,row[1])==row[2]);
    }
#endif
    const char *domain=field_string(PREF_DOMAIN,128),*key=field_string(PREF_KEY,128);
    const char *name=field_string(PREF_NAME,128),*attr=field_string(PREF_ATTR,128);
    const U *offset=view_at(PREF_OFFSET,4),*boolean=view_at(PREF_BOOLEAN,8);
    MUST(domain && key && name && attr && offset && boolean);
    MUST(equal(domain,"com.apple.springboard") && equal(key,"SBEnableDynamicJetsamLimits"));
    MUST(equal(name,"enableDynamicJetsamLimits") && equal(attr,"TB,R,D,N"));
    return lab_defaults_setup(domain,key,name,word(offset),class_target(boolean)==PREF_TRUTH);
}
#endif

static int intact(void) {
    MUST(window && !destination(lowest-1,1) && !destination(lowest+span,1) &&
         !destination(lowest+span-1,2) && !destination(lowest,0));
    for(W i=0;i<region_count;i++) {
        const struct region *r=regions+i;
        MUST((Q)r->view==destination(r->addr,r->size));
        if(i && regions[i-1].addr+regions[i-1].size!=r->addr) {
            MUST(!view_at(r->addr-1,1) && !view_at(r->addr-1,2));
        }
    }
    for(W i=0;i<IMAGES;i++) {
        const Image *im=images+i;
        const U *p=(const U *)destination(im->base,im->length);
        MUST(p && p==im->header && word(p)==0xfeedfacf && word(p+20)+32==im->length);
    }
    MUST(libs[1].exports && mix(FNV_SEED,libs[1].exports,libs[1].size)==TRIE_DIGEST);
    return 1;
}

#ifdef LAB_WORKSPACE
uint64_t lab_display_owner;
#endif
int layout_begin(void) {
#ifdef LAB_WORKSPACE
    if(!fd_transfer(CONTROL,&lab_display_owner,sizeof(lab_display_owner),0) || lab_display_owner>1) return 174;
#endif
    console_fd=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    if(console_fd<0) return 162;
#ifndef EXEC_REUSE
    if(syscall6(167,(long)"apfs",(long)"/mnt",1,(long)"/dev/rvblk0",0,0)) return 163;
    say("DSC mounted 24A446 read only\n");
#endif
    if(!index_cache() || !reserve_layout() || !map_cache() || !headers() ||
       !graph() || !intact() || failure) {
        say("LAYOUT failed line "); say_number(failure); say("\n");
        if(window) release_layout();
        return 164;
    }
    say("LAYOUT one span "); say_number(span);
    say(" gaps "); say_number(gaps); say(" guards 2\n");
#ifdef APPLE_INIT
    if(!kernel_metadata()) {
        say("LIBKERNEL metadata failed line "); say_number(failure); say("\n");
        release_layout();
        return 180;
    }
#ifdef LAB_FRAMEWORKS
    if(!framework_metadata()) {
        say("LIBKERNEL framework audit failed line "); say_number(failure); say("\n");
        release_layout();
        return 180;
    }
#endif
#ifdef LAB_TAGGED
    if(!lab_index_classes()) {
        say("LIBKERNEL class index failure "); say_number(failure); say("\n");
        release_layout();
        return 180;
    }
#endif
#ifdef LAB_METHODS
    if(!index_methods()) {
        say("LIBKERNEL methods failure "); say_number(failure); say("\n");
        release_layout();
        return 180;
    }
#endif
#ifdef LAB_LOOKUP
    if(!lookup_check()) {
        say("LIBKERNEL lookup failure "); say_number(failure); say("\n");
        release_layout();
        return 181;
    }
#endif
#ifdef LAB_IVARS
    if(!field_index()) {
        say("LIBKERNEL ivar failure "); say_number(failure); say("\n");
        release_layout();
        return 185;
    }
#endif
    int code=apple_begin();
    if(!code) {
        say("LIBKERNEL Mach ports verified, pages 16384, repeat init stable\n");
        code=apple_fork_check();
    }
#ifdef APPLE_CALLBACKS
    if(!code) code=run_callbacks();
#endif
#ifdef LAB_LOOKUP
    if(!code && !lab_dispatch_test()) code=182;
#ifdef LAB_INSTANCES
    if(!code && !lab_instance_test()) code=183;
    if(!code && !callbacks_intact()) code=184;
#ifdef LAB_IVARS
    if(!code && !lab_ivar_test()) code=186;
    if(!code && !callbacks_intact()) code=187;
#ifdef LAB_PROPERTIES
    if(!code && !property_index()) {
        say("LIBKERNEL property index failure "); say_number(failure); say("\n");
        code=188;
    }
    if(!code && !lab_property_test()) code=189;
    if(!code && !callbacks_intact()) code=190;
#ifdef LAB_SB_ENTRY
    extern int lab_entry_test(void);
    const U *main_bytes=view_at(SB_MAIN,47*4),*log_bytes=view_at(SB_LOG,17*4);
    Q md=main_bytes?mix(FNV_SEED,main_bytes,47*4):0;
    Q ld=log_bytes?mix(FNV_SEED,log_bytes,17*4):0;
    if(!code && (md!=SB_MAIN_DIGEST || ld!=SB_LOG_DIGEST)) code=191;
#ifdef LAB_DEFAULTS
    if(!code && !defaults_setup()) code=194;
#endif
    if(!code && !lab_entry_test()) code=192;
    if(!code && !callbacks_intact()) code=193;
#endif
#endif
#endif
#endif
#endif
    if(code) {
        say("LIBKERNEL failed "); say_number(code); say("\n");
        release_layout();
        return code;
    }
    say("LIBKERNEL fork child refreshed, parent verified\n");
#ifdef APPLE_CALLBACKS
#ifdef APPLE_LIBS
    say("LIBKERNEL libmalloc coalesced split zeroed, 7 arena and 2 VM allocations balanced\n");
    say("LIBKERNEL libpthread 256 keys, live deletion and reuse, 4 worker destructor calls\n");
#else
    say("LIBKERNEL v5 ordinary and typed allocation, 9 mappings balanced\n");
#endif
    say("LIBKERNEL 2 workers, 3 TSD bases, 4 allocation failures, 10 stack pages released\n");
#ifdef APPLE_THREADS
    say("LIBKERNEL pthread_create rollback, self and duplicate joins rejected\n");
    say("LIBKERNEL 2 joins, wait first and exit first, 2 cleanup handlers, 4 destructors\n");
    say("LIBKERNEL 2 heap results verified, 15 mapping pages released\n");
#ifdef APPLE_SYNC
    say("LIBKERNEL zones arena and VM, batches 10 and 8, calloc and resize failures verified\n");
    say("LIBKERNEL mutex contention, 2 busy trylocks, timeout reacquired lock\n");
    say("LIBKERNEL cond signal 1 broadcast 2, 2 joined zone results, 10 stack pages released\n");
#ifdef APPLE_DISPATCH
    say("LIBKERNEL dispatch 17 serial callbacks FIFO, 2 group generations, 4 notifications\n");
    say("LIBKERNEL dispatch 2 workers overlapped, 1 exclusive barrier, 8 later jobs\n");
    say("LIBKERNEL dispatch semaphore poll and wake, 32 callbacks retired, 10 stack pages released\n");
#ifdef APPLE_BLOCKS
    say("LIBKERNEL blocks 2 deferred add: callbacks, shared counter 41 42, receiver finalized once\n");
    say("LIBKERNEL dispatch_once 2 contenders, 1 initializer, 2 observers, 4 heap blocks disposed\n");
#ifdef APPLE_MAINQUEUE
    say("LIBKERNEL ARC 1 live weak load, 2 zeroed captures, 2 final releases\n");
    say("LIBKERNEL main queue 2 wakeups, 4 FIFO callbacks, 2 direct and 1 inherited calls, 2 nil sends\n");
#ifdef APPLE_RUNLOOP
    say("LIBKERNEL kqueue 2 one-shot timers, 1 cancellation, 2 Mach messages across disable and rearm\n");
    say("LIBKERNEL run loop 1 worker signal, 5 events, 6 main blocks disposed, sources drained\n");
#ifdef LAB_RPC
    say("LIBKERNEL RPC 3 jobs outstanding, replies 2 then 1, timeout 3, late result ignored\n");
    say("LIBKERNEL RPC 1 abandoned reply, new provider PID, only job 4 retried, 9 main blocks disposed\n");
#ifdef LAB_CHANNEL
    say("LIBKERNEL Mach channel scale sync 52 async 54, reconnect and checkin verified\n");
    say("LIBKERNEL Mach channel 3 barriers, 2 handoffs, 1 pending waiter canceled, rights returned\n");
#ifdef LAB_QUEUES
    say("LIBKERNEL queues 4 pending, duplicate and overflow refused, replies 2 then 1 on 2 workers\n");
    say("LIBKERNEL queues 2 waiter disconnects before cancel, 4 Mach events, timer cancellation ordered\n");
#ifdef LAB_SCHEDULING
    say("LIBKERNEL scheduling 5 ordered jobs, 2 sync calls, retained target chain released\n");
    say("LIBKERNEL timers stale delivery suppressed, 3 periodic and 1 delayed fire, cancel drained\n");
#ifdef LAB_DATA
    say("LIBKERNEL data shared leaves, ordered regions, concurrent maps and deferred cleanup\n");
    say("LIBKERNEL data read-only Mach alias across 2 pages and Base64 round trip\n");
    say("LIBKERNEL data async read, EOF, bad descriptor and main queue delivery\n");
#ifdef LAB_XPC_DATA
    say("LIBKERNEL XPC data 0 and 48 inline, 49 and 16397 mapped after sender release\n");
    say("LIBKERNEL XPC data 4 invalid offers rejected, service reused, replies unmapped\n");
#ifdef LAB_VALUES
    say("LIBKERNEL XPC values nested UTF-8, signed, unsigned, double and bool preserved\n");
    say("LIBKERNEL XPC values 5 requests rejected, sync -42, async -42 then 78\n");
    say("LIBKERNEL XPC connection 1 barrier, 1 cancellation and 1 finalizer after replies\n");
#ifdef LAB_ENDPOINTS
    say("LIBKERNEL XPC endpoints 2 peers, local round trip, remote callback, stale endpoint rejected\n");
    say("LIBKERNEL XPC endpoints 16 UUID bytes and signed nanosecond dates preserved\n");
    say("LIBKERNEL XPC endpoints 1 interrupted call, new provider PID, no replay, next call succeeded\n");
#ifdef LAB_OBJECTS
    say("LIBKERNEL XPC objects 13 types, deep copy, ordered arrays and key-based equality\n");
    say("LIBKERNEL XPC objects explicit null preserved, replies 2 then 1, third abandoned\n");
    say("LIBKERNEL XPC objects copied and mismatched routes rejected, one reply per request\n");
#ifdef LAB_TRANSFER
    say("LIBKERNEL XPC transfer typed interruption, reconnect and terminal invalidation\n");
    say("LIBKERNEL XPC transfer fileport round trip, two duplicates and shared offset 8\n");
    say("LIBKERNEL XPC transfer deferred one-shot reply and peer shutdown notice\n");
#ifdef LAB_REGISTRY
    say("LIBKERNEL bootstrap two jobs queued before check-in, dynamic callback reached\n");
    say("LIBKERNEL bootstrap duplicate, unknown, active and unsupported requests rejected\n");
    say("LIBKERNEL bootstrap drain 2 then 1 then 0, late job refused, worker reaped\n");
#ifdef LAB_STRINGS
    say("LIBKERNEL strings 16640 overlap cases, unsigned bytes and guarded page edges\n");
    say("LIBKERNEL strings bounded copies, search, tokens and two independent duplicates\n");
    say("LIBKERNEL strings LP64 conversions, overflow end pointers and thread-local errors\n");
#ifdef LAB_SYSTEM
    say("LIBKERNEL system two contending workers, owner checks and recursive release\n");
    say("LIBKERNEL system typed allocation, zero fill, resize preservation and overflow\n");
    say("LIBKERNEL system launchd metadata, shared descriptor offset and error paths\n");
#ifdef LAB_OBJC_RUNTIME
    say("LIBKERNEL ObjC three classes, metaclasses, interned selectors and inherited methods\n");
    say("LIBKERNEL ObjC compiled sends, super, nil and 256 full-width calls c84a0a14db8c3f25\n");
    say("LIBKERNEL ObjC four objects, nested pools, weak reassignment and final release\n");
#ifdef LAB_TAGGED
    class_report();
    say("LIBKERNEL tagged 263 slots, signed and unsigned payloads, reserved tag rejected\n");
    say("LIBKERNEL tagged sends, weak slots and pool drains without allocation\n");
#ifdef LAB_METHODS
    method_report();
#ifdef LAB_LOOKUP
    lookup_report();
#ifdef LAB_INSTANCES
    lab_instance_report();
#ifdef LAB_IVARS
    field_report();
#ifdef LAB_PROPERTIES
    property_report();
#ifdef LAB_SB_ENTRY
    extern void lab_entry_report(void);
#ifndef LAB_DEFAULTS
    say("LIBKERNEL SB entry 47 instructions, log helper 17, source digests ");
    say_number(md); say(" "); say_number(ld); say("\n");
#endif
    lab_entry_report();
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
    return 0;
}

// Pause after constructors and binds, before handing control to the app.
int layout_ready(void) {
    if(!intact()) return 165;
    say("LAYOUT dependency edges cached "); say_number(cache_hits);
    say(" project "); say_number(project_edges); say("\n");
#ifdef EXEC_REUSE
    snapshot.pid=syscall6(SYS_getpid,0,0,0,0,0,0);
    Q ack=0;
    if(!fd_transfer(REPORT,&snapshot,sizeof(snapshot),1) ||
       !fd_transfer(CONTROL,&ack,sizeof(ack),0) || ack!=snapshot.pid ||
       syscall6(SYS_close,REPORT,0,0,0,0,0) || syscall6(SYS_close,CONTROL,0,0,0,0,0) ||
       !intact()) return 173;
    say("REUSE client rechecked after resume\n");
#else
    int child;
    long pid=syscall_fork(&child);
    if(pid<0) return 166;
    if(child) {
        int ok=intact() && release_layout();
        syscall6(SYS_exit,ok?0:167,0,0,0,0,0);
        __builtin_unreachable();
    }
    int status=0;
    if(syscall6(7,pid,(long)&status,0,0,0,0)!=pid || status || !intact()) return 168;
    say("LAYOUT child inherited and released, parent intact\n");
#endif
    return 0;
}
int layout_finish(int code) {
    int verified=intact();
#ifdef APPLE_INIT
#ifdef APPLE_CALLBACKS
    if(!callbacks_intact()) return 218;
    say("LIBKERNEL main thread storage intact after client\n");
#endif
#ifdef APPLE_LIBS
    if(!finish_libraries()) return 236;
    say("LIBKERNEL libpthread 2 main destructor calls after client, libmalloc arena empty\n");
#endif
    if(!apple_intact()) return 188;
    say("LIBKERNEL cached ports live after client\n");
#endif
    if(!release_layout() || !verified || failure) return 169;
#ifdef EXEC_REUSE
    say("REUSE client released after result ");
#else
    say("LAYOUT parent released after result ");
#endif
    say_number(code); say("\n");
    syscall6(SYS_close,console_fd,0,0,0,0,0);
    return code;
}
