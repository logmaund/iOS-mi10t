"""Run the project linkers inside a single, file-backed cache layout on both profiles."""
from pathlib import Path
import json, os, re, shutil, sys

here=Path(__file__).resolve().parent
sys.path[:0]=[str(here.parent/x) for x in ('cache','dynprobe')]
from test_cache import MATRIX, DISK_SHA, digest, inventory, need, build_root, check_boot, package, run_profiles
from inventory import audit
from test_services import expected
from fixtures import build as arm64
from fixture import build as arm64e
from startup import scenarios
import apple_build, animation_model
import defaults_model,priority_model,user_model,io_model,sqlite_model,language_model,version_model,path_model,restore_model,migration_model,wallpaper_model,snapshot_model,chrono_model,uikit_model,event_model,workspace_model,composition_model,controller_model,splash_model,buttons_model,restart_model,appearance_model,preferences_model,policy_model,alerts_model,notification_model
import frameworks as fw


def reference(lab,work,apple=False,callbacks=False,libraries=False,threads=False,sync=False,dispatch=False,blocks=False,mainqueue=False,runloop=False,rpc=False,frameworks=False,channel=False,queues=False,scheduling=False,buffers=False,xpc_data=False,values=False,endpoints=False,objects=False,transfer=False,registry=False,strings=False,syscalls=False,objc_runtime=False,tagged=False,methods=False,lookup=False,instances=False,ivars=False,properties=False,sb_entry=False,defaults=False,priority=False,users=False,io=False,sqlite=False,language=False,version=False,paths=False,restore=False,migration=False,wallpaper=False,snapshots=False,chrono=False,uikit=False,events=False,workspace=False,composition=False,controller=False,splash=False,buttons=False,restart=False,appearance=False,preferences=False,policy=False,alerts=False,notification_center=False,scene_space=False,scene_holder=False,visibility=False,scene_queue=False,root_layout=False,root_init=False,teardown=False,weak_table=False,trait_lookup=False,auto_init=False,lifetime=False,construct=False,scene_assistant=False,delegate_context=False,extended_srgb=False,colour_store=False,animation_registry=False):
    disk,report=inventory(lab,work)
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    maps=cache.maps
    low=maps[0][0]
    span=maps[-1][1]-low
    gaps=[(a[1]-low,b[0]-a[1]) for a,b in zip(maps,maps[1:]) if b[0]!=a[1]]
    need(len(maps)==103 and span==report['sample']['size']+sum(n for _,n in gaps)
         and len(gaps)==40 and span<8*1024**3,'Layout constraints')
    report['layout']=dict(low=low,span=span,gaps=[list(g) for g in gaps])
    report['trie_digest']=audit.mix(audit.SEED,cache.trie(report['roots'][0]))
    if apple:
        report['libkernel']=apple_build.provenance(lab,callbacks)
        if libraries: report['libraries']=apple_build.library_inputs(lab,threads=threads,sync=sync,dispatch=dispatch,blocks=blocks)
        if threads: report['threads']=True
        if sync: report['sync']=True
        if dispatch: report['dispatch']=True
        if blocks: report['blocks']=True
        if mainqueue: report['mainqueue']=True
        if runloop: report['runloop']=True
        if rpc: report['rpc']=True
        if objects: report['objects']=True
        if transfer: report['transfer']=True
        if registry: report['registry']=True
        if strings: report['strings']=True
        if syscalls: report['syscalls']=True
        if objc_runtime: report['objc_runtime']=True
        if tagged:
            from cache_classes import scan
            report['tagged']=scan(cache,report['roots'][0])
        if lookup:
            from cache_lookup import reference_lookup
            report['lookup']=reference_lookup(cache,report,instances,ivars,properties)
        elif methods:
            from method_index import inspect_methods
            report['methods']=inspect_methods(cache,report['roots'][0])
        if endpoints: report['endpoints']=True
        if values: report['values']=True
        if xpc_data: report['xpc_data']=True
        if buffers: report['buffers']=True
        if scheduling: report['scheduling']=True
        if queues: report['queues']=True
        if channel: report['channel']=True
        if frameworks: report['frameworks']=fw.inventory(cache)
        if callbacks: report['callbacks']=list(apple_build.WRAPPERS)
        report['system']=apple_build.cache_reference(cache,audit)
    if sb_entry:
        import entry_model
        report['sb_entry']=entry_model.inputs(lab,work,report)[0]
    if defaults:
        report['defaults']=defaults_model.inspect(lab,report)[0]
    if priority:
        report['priority']=priority_model.inspect(lab,report)[0]
    if users:
        report['users']=user_model.inspect(lab,report)[0]
    if io:
        report['io']=io_model.inspect(lab,report)[0]
    if sqlite:
        report['sqlite']=sqlite_model.inspect(lab,report)[0]
    if language:
        report['language']=language_model.inspect(lab,report)[0]
    if version:
        report['version']=version_model.inspect(lab,report)[0]
        report['version_plist']=version_model.system_plist(lab)
    if paths:
        report['paths']=path_model.inspect(lab,report)[0]
    if restore:
        report['restore']=restore_model.inspect(lab,report)[0]
    if migration:
        report['migration']=migration_model.inspect(lab,report)[0]
    if wallpaper:
        report['wallpaper']=wallpaper_model.inspect(lab,report)[0]
    if snapshots:
        report['snapshots']=snapshot_model.inspect(lab,report)[0]
    if chrono:
        report['chrono']=chrono_model.inspect(lab,report)[0]
    if uikit:
        report['uikit']=uikit_model.inspect(lab,report)[0]
    if events:
        report['events']=event_model.inspect(lab,report)[0]
    if workspace:
        report['workspace']=workspace_model.inspect(lab,report)[0]
    if scene_space: report['scene_space']=True
    if scene_holder: report['scene_holder']=True
    if visibility: report['visibility']=True
    if scene_queue: report['scene_queue']=True
    if root_layout: report['root_layout']=True
    if root_init: report['root_init']=True
    if teardown: report['teardown']=True
    if weak_table: report['weak_table']=True
    if trait_lookup: report['trait_lookup']=True
    if auto_init: report['auto_init']=True
    if lifetime:
        import lifetime_model
        report['lifetime']=lifetime_model.inspect(lab)
        if scene_assistant: report['scene_assistant']=lifetime_model.inspect_scene_assistant(lab)
        if construct: report['construct']=lifetime_model.inspect_construction(lab)
    if composition: report['composition']=composition_model.inspect(lab,report)[0]
    if controller: report['controller']=controller_model.inspect(lab,report)[0]
    if delegate_context: report['delegate_context']=lifetime_model.inspect_delegate_context(lab,report)
    if extended_srgb:
        from root_model import inspect_colour
        report['extended_srgb']=inspect_colour(lab,report)
        if colour_store:
            from root_model import inspect_colour_store
            report['colour_store']=inspect_colour_store(lab,report)
        if animation_registry:
            report['animation_registry']=animation_model.inspect(lab,report)
    if splash: report['splash']=splash_model.inspect(lab,report)[0]
    if buttons: report['buttons']=buttons_model.inspect(lab,report)[0]
    if restart: report['restart']=restart_model.inspect(lab,report)[0]
    if appearance: report['appearance']=appearance_model.inspect(lab,report)[0]
    if preferences: report['preferences']=preferences_model.inspect(lab,report)[0]
    if policy: report['policy']=policy_model.inspect(lab,report)[0]
    if alerts: report['alerts']=alerts_model.inspect(lab,report)[0]
    if notification_center: report['notification_center']=notification_model.inspect(lab,report)[0]
    return disk,report


def header(report,reuse=False):
    layout=report['layout']
    # The interpreter must start before any relocations are available.
    # Use inline character arrays instead of a table of absolute pointers.
    return (('#define EXEC_REUSE 1\n' if reuse else '')+
            ('#define APPLE_INIT 1\n' if 'libkernel' in report else '')+
            ('#define APPLE_DISPATCH 1\n' if 'dispatch' in report else '')+
            ('#define APPLE_BLOCKS 1\n' if 'blocks' in report else '')+
            ('#define APPLE_MAINQUEUE 1\n' if 'mainqueue' in report else '')+
            ('#define APPLE_RUNLOOP 1\n' if 'runloop' in report else '')+
            ('#define LAB_OBJECTS 1\n' if 'objects' in report else '')+
            ('#define LAB_TRANSFER 1\n' if 'transfer' in report else '')+
            ('#define LAB_REGISTRY 1\n' if 'registry' in report else '')+
            ('#define LAB_STRINGS 1\n' if 'strings' in report else '')+
            ('#define LAB_SYSTEM 1\n' if 'syscalls' in report else '')+
            ('#define LAB_OBJC_RUNTIME 1\n' if 'objc_runtime' in report else '')+
            ('#define LAB_TAGGED 1\n' if 'tagged' in report else '')+
            ('#define LAB_METHODS 1\n' if 'methods' in report else '')+
            ('#define LAB_LOOKUP 1\n' if 'lookup' in report else '')+
            ('#define LAB_INSTANCES 1\n' if 'instances' in report else '')+
            (('#define LAB_SB_ENTRY 1\n#define SB_MAIN {entry}ULL\n#define SB_LOG {log}ULL\n'
              '#define SB_MAIN_DIGEST {main}ULL\n#define SB_LOG_DIGEST {helper}ULL\n').format(**report['sb_entry'])
             if 'sb_entry' in report else '')+
            (notification_model.header(report['notification_center']) if 'notification_center' in report else '')+
            (alerts_model.header(report['alerts']) if 'alerts' in report else '')+
            (policy_model.header(report['policy']) if 'policy' in report else '')+
            (preferences_model.header(report['preferences']) if 'preferences' in report else '')+
            (appearance_model.header(report['appearance']) if 'appearance' in report else '')+
            (restart_model.header(report['restart']) if 'restart' in report else '')+
            (buttons_model.header(report['buttons']) if 'buttons' in report else '')+
            (splash_model.header(report['splash']) if 'splash' in report else '')+
            (controller_model.header(report['controller']) if 'controller' in report else '')+
            ('#define LAB_TRAIT_LOOKUP 1\n' if 'trait_lookup' in report else '')+
            (animation_model.header(report['animation_registry']) if 'animation_registry' in report else '')+
            ('#define LAB_COLOUR_STORE 1\n' if 'colour_store' in report else '')+
            ('#define LAB_TEARDOWN 1\n' if 'teardown' in report else '')+
            (composition_model.header(report['composition']) if 'composition' in report else '')+
            (workspace_model.header(report['workspace']) if 'workspace' in report else '')+
            (event_model.header(report['events']) if 'events' in report else '')+
            (uikit_model.header(report['uikit']) if 'uikit' in report else '')+
            (chrono_model.header(report['chrono']) if 'chrono' in report else '')+
            (snapshot_model.header(report['snapshots']) if 'snapshots' in report else '')+
            (wallpaper_model.header(report['wallpaper']) if 'wallpaper' in report else '')+
            (migration_model.header(report['migration']) if 'migration' in report else '')+
            (restore_model.header(report['restore']) if 'restore' in report else '')+
            (path_model.header(report['paths']) if 'paths' in report else '')+
            (version_model.header(report) if 'version' in report else '')+
            (language_model.header(report['language']) if 'language' in report else '')+
            (sqlite_model.header(report['sqlite']) if 'sqlite' in report else '')+
            (io_model.header(report['io']) if 'io' in report else '')+
            (user_model.header(report['users']) if 'users' in report else '')+
            (priority_model.header(report['priority']) if 'priority' in report else '')+
            (defaults_model.header(report['defaults']) if 'defaults' in report else '')+
            ('#define LAB_PROPERTIES 1\n' if 'properties' in report else '')+
            ('#define LAB_IVARS 1\n' if 'ivars' in report else '')+
            ('#define LAB_ENDPOINTS 1\n' if 'endpoints' in report else '')+
            ('#define LAB_VALUES 1\n' if 'values' in report else '')+
            ('#define LAB_XPC_DATA 1\n' if 'xpc_data' in report else '')+
            ('#define LAB_DATA 1\n' if 'buffers' in report else '')+
            ('#define LAB_SCHEDULING 1\n' if 'scheduling' in report else '')+
            ('#define LAB_QUEUES 1\n' if 'queues' in report else '')+
            ('#define LAB_CHANNEL 1\n' if 'channel' in report else '')+
            ('#define LAB_FRAMEWORKS 1\n' if 'frameworks' in report else '')+
            ('#define LAB_RPC 1\n' if 'rpc' in report else '')+
            ('#define APPLE_SYNC 1\n' if 'sync' in report else '')+
            ('#define APPLE_THREADS 1\n' if 'threads' in report else '')+
            ('#define APPLE_LIBS 1\n' if 'libraries' in report else '')+
            ('#define APPLE_CALLBACKS 1\n' if 'callbacks' in report else '')+
            f'#define LAYOUT_LOW {layout["low"]}ULL\n#define LAYOUT_SPAN {layout["span"]}ULL\n'
            f'#define LAYOUT_GAPS {len(layout["gaps"])}u\n#define TRIE_DIGEST {report["trie_digest"]}ULL\n'
            'static const char roots[][128]={'+','.join(map(json.dumps,report['roots']))+'};\n'
            'static const char entry_name[]='+json.dumps(report['entry'])+';\n')


def payload(name):
    if name=='baseline':
        return 'classes',{'libClasses.dylib':'base.dylib'},57
    files,code,_=scenarios()['base']
    return 'app',files,code


def stage(lab,work,name,report,reuse=False,*,home=False):
    out=work/'build'
    out.mkdir(exist_ok=True,parents=True)
    (out/'launch.h').write_text(header(report,reuse))
    features={key:key in report for key in ('callbacks','libraries','threads','sync','dispatch','blocks','mainqueue','runloop','rpc','channel','queues','scheduling','buffers','xpc_data','values','endpoints','objects','transfer','registry','strings','syscalls','objc_runtime','tagged','lookup','instances','ivars','properties','sb_entry','defaults','priority','users','io','sqlite','language','version','paths','restore','migration','wallpaper','snapshots','chrono','uikit','events','workspace','composition','controller','splash','buttons','restart','appearance','preferences','policy','alerts','notification_center','scene_space','scene_holder','visibility','scene_queue','root_layout','root_init','teardown','weak_table','trait_lookup','auto_init','lifetime','construct','scene_assistant','delegate_context','extended_srgb','colour_store','animation_registry')}
    if features['properties']:
        from property_index import assembly
        (out/'property_bodies.s').write_text(assembly(report['properties']))
    if features['sb_entry']:
        import entry_model
        (out/'entry_path.s').write_text(entry_model.assembly(entry_model.inputs(lab,work.parent,report),
            defaults_model.plan(lab,report,name)))
    libs=apple_build.build(lab,out,name,home=home,**features) if 'libkernel' in report else []
    if name=='baseline': arm64(lab,out,layout=True,startup_libs=libs)
    else: arm64e(lab,out,initializers=True,layout=True,startup_libs=libs)
    if libs: apple_build.verify(lab,out,name,**features)
    program,files,_=payload(name)
    def programs(bindir,call):
        shutil.copy2(out/program,bindir/'linked')
        (bindir/'linked').chmod(0o700)
        if reuse:
            binaries=['supervisor','rpc_scale'] if features['rpc'] else ['supervisor']
            for binary in binaries:
                flags=['-DLAB_RPC'] if features['rpc'] else []
                if features['workspace'] and binary=='supervisor': flags.append('-DLAB_WORKSPACE')
                if features['xpc_data'] and binary=='rpc_scale': flags.append('-DLAB_XPC_DATA')
                if features['values'] and binary=='rpc_scale': flags.append('-DLAB_VALUES')
                if features['endpoints']: flags.append('-DLAB_ENDPOINTS')
                if features['objects']: flags.append('-DLAB_OBJECTS')
                if features['transfer']: flags.append('-DLAB_TRANSFER')
                if features['registry']: flags.append('-DLAB_REGISTRY')
                call(lab/'bin/clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
                     '-fno-stack-protector','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',
                     *flags,'-c',here/(binary+'.c'),'-o',binary+'.o')
                call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
                     '-e','_start',binary+'.o','-o',bindir/binary)
                (bindir/binary).chmod(0o700)
    helpers=['linked'] if reuse else []
    if features['rpc']: helpers.append('rpc_scale')
    libs={k:out/v for k,v in files.items()}
    return build_root(lab,work,['supervisor' if reuse else 'linked'],programs,
                      helpers=helpers,resources=restore_model.FILES if features['restore'] else path_model.FILES if features['paths'] else None,
                      libraries={'dyld':out/'dyld',**libs})


def transcript(name,report,reuse=False):
    _,_,code=payload(name)
    if name=='baseline':
        dyn=[s for s in expected('base') if s.startswith('DYN ')]
        pos=dyn.index('DYN main entered')
    else:
        dyn=['DYN format 12 verified',*scenarios()['base'][2]]
        pos=len(dyn)
    layout=report['layout']
    edges='cached 0 project 1' if name=='baseline' else 'cached 4 project 4'
    prepared=[f'LAYOUT one span {layout["span"]} gaps {len(layout["gaps"])} guards 2']
    if 'libkernel' in report:
        fingerprint=report['system']['metadata']['digest']
        prepared+=[
            f'LIBKERNEL cache 42 images, 5 initializer offsets, 64 class slots, digest {fingerprint}',
            'LIBKERNEL libSystem reexports 5 startup symbols from libsystem_kernel',
            *fw.transcript(report,name),
            'LIBKERNEL Mach ports verified, pages 16384, repeat init stable',
            'LIBKERNEL fork child refreshed, parent verified']
    if 'callbacks' in report:
        if 'libraries' in report:
            prepared+=['LIBKERNEL libmalloc coalesced split zeroed, 7 arena and 2 VM allocations balanced',
                       'LIBKERNEL libpthread 256 keys, live deletion and reuse, 4 worker destructor calls']
        else:
            prepared.append('LIBKERNEL v5 ordinary and typed allocation, 9 mappings balanced')
        prepared+=['LIBKERNEL 2 workers, 3 TSD bases, 4 allocation failures, 10 stack pages released']
    if 'threads' in report:
        prepared+=['LIBKERNEL pthread_create rollback, self and duplicate joins rejected',
                   'LIBKERNEL 2 joins, wait first and exit first, 2 cleanup handlers, 4 destructors',
                   'LIBKERNEL 2 heap results verified, 15 mapping pages released']
    if 'sync' in report:
        prepared+=['LIBKERNEL zones arena and VM, batches 10 and 8, calloc and resize failures verified',
                   'LIBKERNEL mutex contention, 2 busy trylocks, timeout reacquired lock',
                   'LIBKERNEL cond signal 1 broadcast 2, 2 joined zone results, 10 stack pages released']
    if 'dispatch' in report:
        prepared+=['LIBKERNEL dispatch 17 serial callbacks FIFO, 2 group generations, 4 notifications',
                   'LIBKERNEL dispatch 2 workers overlapped, 1 exclusive barrier, 8 later jobs',
                   'LIBKERNEL dispatch semaphore poll and wake, 32 callbacks retired, 10 stack pages released']
    if 'blocks' in report:
        prepared+=['LIBKERNEL blocks 2 deferred add: callbacks, shared counter 41 42, receiver finalized once',
                   'LIBKERNEL dispatch_once 2 contenders, 1 initializer, 2 observers, 4 heap blocks disposed']
    if 'mainqueue' in report:
        prepared+=['LIBKERNEL ARC 1 live weak load, 2 zeroed captures, 2 final releases',
                   'LIBKERNEL main queue 2 wakeups, 4 FIFO callbacks, 2 direct and 1 inherited calls, 2 nil sends']
    if 'runloop' in report:
        prepared+=['LIBKERNEL kqueue 2 one-shot timers, 1 cancellation, 2 Mach messages across disable and rearm',
                   'LIBKERNEL run loop 1 worker signal, 5 events, 6 main blocks disposed, sources drained']
    if 'rpc' in report:
        prepared+=['LIBKERNEL RPC 3 jobs outstanding, replies 2 then 1, timeout 3, late result ignored',
                   'LIBKERNEL RPC 1 abandoned reply, new provider PID, only job 4 retried, 9 main blocks disposed']
    if 'channel' in report:
        prepared+=['LIBKERNEL Mach channel scale sync 52 async 54, reconnect and checkin verified',
                   'LIBKERNEL Mach channel 3 barriers, 2 handoffs, 1 pending waiter canceled, rights returned']
    if 'queues' in report:
        prepared+=['LIBKERNEL queues 4 pending, duplicate and overflow refused, replies 2 then 1 on 2 workers',
                   'LIBKERNEL queues 2 waiter disconnects before cancel, 4 Mach events, timer cancellation ordered']
    if 'scheduling' in report:
        prepared+=['LIBKERNEL scheduling 5 ordered jobs, 2 sync calls, retained target chain released',
                   'LIBKERNEL timers stale delivery suppressed, 3 periodic and 1 delayed fire, cancel drained']
    if 'buffers' in report:
        prepared+=['LIBKERNEL data shared leaves, ordered regions, concurrent maps and deferred cleanup',
                   'LIBKERNEL data read-only Mach alias across 2 pages and Base64 round trip',
                   'LIBKERNEL data async read, EOF, bad descriptor and main queue delivery']
    if 'xpc_data' in report:
        prepared+=['LIBKERNEL XPC data 0 and 48 inline, 49 and 16397 mapped after sender release',
                   'LIBKERNEL XPC data 4 invalid offers rejected, service reused, replies unmapped']
    if 'values' in report:
        prepared+=['LIBKERNEL XPC values nested UTF-8, signed, unsigned, double and bool preserved',
                   'LIBKERNEL XPC values 5 requests rejected, sync -42, async -42 then 78',
                   'LIBKERNEL XPC connection 1 barrier, 1 cancellation and 1 finalizer after replies']
    if 'endpoints' in report:
        prepared+=['LIBKERNEL XPC endpoints 2 peers, local round trip, remote callback, stale endpoint rejected',
                   'LIBKERNEL XPC endpoints 16 UUID bytes and signed nanosecond dates preserved',
                   'LIBKERNEL XPC endpoints 1 interrupted call, new provider PID, no replay, next call succeeded']
    if 'objects' in report:
        prepared+=['LIBKERNEL XPC objects 13 types, deep copy, ordered arrays and key-based equality',
                   'LIBKERNEL XPC objects explicit null preserved, replies 2 then 1, third abandoned',
                   'LIBKERNEL XPC objects copied and mismatched routes rejected, one reply per request']
    if 'transfer' in report:
        prepared+=['LIBKERNEL XPC transfer typed interruption, reconnect and terminal invalidation',
                   'LIBKERNEL XPC transfer fileport round trip, two duplicates and shared offset 8',
                   'LIBKERNEL XPC transfer deferred one-shot reply and peer shutdown notice']
    if 'registry' in report:
        prepared+=['LIBKERNEL bootstrap two jobs queued before check-in, dynamic callback reached',
                   'LIBKERNEL bootstrap duplicate, unknown, active and unsupported requests rejected',
                   'LIBKERNEL bootstrap drain 2 then 1 then 0, late job refused, worker reaped']
    if 'strings' in report:
        prepared+=['LIBKERNEL strings 16640 overlap cases, unsigned bytes and guarded page edges',
                   'LIBKERNEL strings bounded copies, search, tokens and two independent duplicates',
                   'LIBKERNEL strings LP64 conversions, overflow end pointers and thread-local errors']
    if 'syscalls' in report:
        prepared+=['LIBKERNEL system two contending workers, owner checks and recursive release',
                   'LIBKERNEL system typed allocation, zero fill, resize preservation and overflow',
                   'LIBKERNEL system launchd metadata, shared descriptor offset and error paths']
    if 'objc_runtime' in report:
        prepared+=['LIBKERNEL ObjC three classes, metaclasses, interned selectors and inherited methods',
                   'LIBKERNEL ObjC compiled sends, super, nil and 256 full-width calls c84a0a14db8c3f25',
                   'LIBKERNEL ObjC four objects, nested pools, weak reassignment and final release']
    if 'tagged' in report:
        meta=report['tagged']
        prepared+=[f"LIBKERNEL class index {meta['count']} names, {meta['springboard']} SpringBoard, digest {meta['digest']}",
                   'LIBKERNEL tagged 263 slots, signed and unsigned payloads, reserved tag rejected',
                   'LIBKERNEL tagged sends, weak slots and pool drains without allocation']
    if 'methods' in report:
        from method_index import method_lines
        prepared+=method_lines(report['methods'])
    if 'lookup' in report:
        from cache_lookup import lookup_lines
        prepared+=lookup_lines(report['lookup'])
    if 'instances' in report:
        from instance_model import lines as instance_lines
        prepared+=instance_lines(report['instances'])
    if 'ivars' in report:
        from ivar_index import lines as ivar_lines
        prepared+=ivar_lines(report['ivars'])
    if 'properties' in report:
        from property_index import lines as property_lines
        prepared+=property_lines(report['properties'])
    if 'defaults' in report:
        prepared+=defaults_model.lines(1322 if 'uikit' in report else 1282 if 'chrono' in report else 1254 if 'snapshots' in report else 1007 if 'wallpaper' in report else 801 if 'migration' in report else 431 if 'restore' in report else 281 if 'paths' in report else 196 if 'version' in report else 152 if 'language' in report else 133 if 'sqlite' in report else 126 if 'io' in report else 105 if 'users' in report else 63 if 'priority' in report else 61,preferences='preferences' in report,alerts='alerts' in report)
        if 'priority' in report: prepared+=priority_model.lines()
        if 'users' in report: prepared+=user_model.lines('wallpaper' in report)
        if 'io' in report: prepared+=io_model.lines()
        if 'sqlite' in report: prepared+=sqlite_model.lines()
        if 'language' in report: prepared+=language_model.lines()
        if 'version' in report: prepared+=version_model.lines('snapshots' in report)
        if 'paths' in report: prepared+=path_model.lines()
        if 'workspace' in report: prepared+=workspace_model.lines()
        if 'composition' in report: prepared+=composition_model.lines()
        if 'scene_space' in report: prepared.append(composition_model.SPACE_LINE)
        if 'scene_holder' in report: prepared.append(composition_model.HOLDER_LINE)
        if 'visibility' in report: prepared.append('LIBKERNEL SB visibility 4 foreground frames, 8 deferred requests, 4 resumed frames')
        if 'scene_queue' in report: prepared.append('LIBKERNEL SB lifecycle queue 32 deliveries, 24 transitions, 8 duplicates ignored')
        if 'controller' in report: prepared+=controller_model.lines()
        if 'splash' in report: prepared+=splash_model.lines()
        if 'buttons' in report: prepared+=buttons_model.lines()
        if 'restart' in report: prepared+=restart_model.lines()
        if 'appearance' in report: prepared+=appearance_model.lines()
        if 'preferences' in report: prepared+=preferences_model.lines()
        if 'policy' in report: prepared+=policy_model.lines()
        if 'alerts' in report: prepared+=alerts_model.lines()
        if 'notification_center' in report: prepared+=notification_model.lines()
        if 'events' in report: prepared+=event_model.lines()
        if 'uikit' in report: prepared+=uikit_model.lines()
        if 'chrono' in report: prepared+=chrono_model.lines()
        if 'snapshots' in report: prepared+=snapshot_model.lines()
        if 'wallpaper' in report: prepared+=wallpaper_model.lines()
        if 'migration' in report: prepared+=migration_model.lines()
        elif 'restore' in report: prepared+=restore_model.lines()
    elif 'sb_entry' in report:
        from entry_model import lines as entry_lines
        prepared+=entry_lines(report['sb_entry'])
    prepared+=[*dyn[:pos],'LAYOUT dependency edges '+edges]
    if reuse:
        ready=[report['rows'][1].replace('private','shared'),*report['rows'][2:-2],*prepared]
        completed=['REUSE client rechecked after resume',*dyn[pos:]]
        if 'callbacks' in report: completed.append('LIBKERNEL main thread storage intact after client')
        if 'libraries' in report: completed.append('LIBKERNEL libpthread 2 main destructor calls after client, libmalloc arena empty')
        if 'libkernel' in report: completed.append('LIBKERNEL cached ports live after client')
        completed.append(f'REUSE client released after result {code}')
        return ['ARCH supervisor','REUSE mounted 24A446 read only',*ready,'REUSE first exec ready',*ready,
                'REUSE two live execs agree on 103 mappings from 78 files, offset mismatch rejected',
                *completed,'REUSE first exited 57, resuming second',*completed,
                'REUSE second exited 57, restarting alone',*ready,*completed,
                'REUSE fresh exec matched after teardown and exited 57',
                *(['REUSE 15 providers reaped and directory closed'] if 'registry' in report else
                  ['REUSE 12 providers reaped and directory closed'] if 'endpoints' in report else
                  ['REUSE three service pairs reaped and directory closed'] if 'rpc' in report else []),
                'fork: child ran it and exited with 0','ARCH finished']
    return ['ARCH linked',*report['rows'][:-2],*prepared,
            'LAYOUT child inherited and released, parent intact',*dyn[pos:],
            f'LAYOUT parent released after result {code}',
            f'fork: child ran it and exited with {code}','ARCH finished']


def check(text,name,report,reuse=False):
    text=text.replace('\r','')
    check_boot(text,name)
    need('virtio_blk=1' in text and 'virtio-blk: /dev/rvblk0 in slot ' in text and
         text.count('apfs: volume 0 "Rave24A446.D52gSystemCryptex"')==1,'Cache disk')
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',s) for s in text.splitlines()
          if s.startswith(('ARCH ','DSC ','LAYOUT ','LIBKERNEL ','REUSE ','DYN ','fork: '))]
    need(rows==transcript(name,report,reuse),(name,rows))
    mode='3 execs, shared read-only mappings, ' if reuse else 'single cache span, inherited view, '
    if 'libkernel' in report: mode+='Apple libkernel startup, '
    if 'callbacks' in report: mode+='v5 callbacks and 2 workers, '
    if 'libraries' in report: mode+='Apple early malloc and pthread TSD, '
    if 'threads' in report: mode+='Apple pthread create/exit/join, '
    if 'sync' in report: mode+='Apple zone dispatch, mutex and condition variables, '
    if 'objects' in report: mode+='XPC copies, equality, null and reply routing, '
    if 'transfer' in report: mode+='XPC errors, fileports and reply handoff, '
    if 'registry' in report: mode+='bootstrap registry and transaction drain, '
    if 'strings' in report: mode+='memory and string functions, '
    if 'syscalls' in report: mode+='locks, allocations and files, '
    if 'objc_runtime' in report: mode+='Objective-C runtime, '
    if 'tagged' in report: mode+='tagged pointers and cache class index, '
    if 'methods' in report: mode+='superclasses and method lists, '
    if 'lookup' in report: mode+='inherited and category dispatch, '
    if 'instances' in report: mode+='cache proxy object lifetime, '
    if 'buttons' in report: mode+='hardware buttons, app changes and icon visibility, '
    if 'restart' in report: mode+='restart queries, snapshot migration and scene manager, '
    if 'appearance' in report: mode+='appearance updates, capture layout and user session, '
    if 'preferences' in report: mode+='defaults providers, thermal and backlight setup, '
    if 'policy' in report: mode+='authentication policy and observer setup, '
    if 'scene_queue' in report:
        from panel_capture import verify_lifecycle
        verify_lifecycle(text)
        mode+='queued scene lifecycle, '
    if 'root_layout' in report:
        from panel_capture import verify_root_order
        verify_root_order(text)
        mode+='isolated SpringBoard root layout, '
    if 'root_init' in report:
        from root_model import verify_stop
        verify_stop(text,'teardown' in report,'weak_table' in report,'trait_lookup' in report,'auto_init' in report,'lifetime' in report,'construct' in report,'scene_assistant' in report,'delegate_context' in report,'extended_srgb' in report,'colour_store' in report,'animation_registry' in report)
        if 'animation_registry' in report: mode+='AnimationKit static type binding model, '
        if 'colour_store' in report: mode+='interpreted UIView store and drawing reader, '
        if 'extended_srgb' in report: mode+='guest extended sRGB handoff, '
        if 'delegate_context' in report: mode+='SBApp field identity and partial context rejection, '
        if 'scene_assistant' in report: mode+='strong assistant slot and required scene delegate, '
        if 'construct' in report: mode+='controller allocation preflight and weak scene read, '
        if 'lifetime' in report: mode+='controller teardown handoff, '
        if 'auto_init' in report: mode+='automatic class initialization, '
        if 'trait_lookup' in report: mode+='inherited UIKit trait lookup, '
        if 'weak_table' in report: mode+='Foundation weak table, '
        if 'teardown' in report: mode+='custom deallocation registration, '
        mode+='UIKit class initialization boundary, '
    if 'visibility' in report: mode+='foreground/background redraw, '
    if 'scene_holder' in report: mode+='weak context binder holder, '
    if 'scene_space' in report: mode+='scene coordinate space, '
    if 'notification_center' in report: mode+='user notification center and post-launch services, '
    if 'alerts' in report: mode+='modal presenter and deferred alert queues, '
    if 'splash' in report: mode+='display, SplashBoard, library observers and scene hosting, '
    if 'controller' in report: mode+='status domains and application controller, '
    if 'composition' in report: mode+='scene rotation, keyboard, launch and layer transactions, '
    if 'workspace' in report: mode+='FrontBoard workspace and IOSurface window, '
    if 'events' in report: mode+='SpringBoard instance and bounded event loop, '
    if 'uikit' in report: mode+='shell options and UIKit principal lookup, '
    if 'chrono' in report: mode+='Chrono, session cleanup and Backlight host flag, '
    if 'snapshots' in report: mode+='snapshots, defaults migration and restore writes, '
    if 'wallpaper' in report: mode+='session and wallpaper cleanup, '
    if 'migration' in report: mode+='container migration and image cleanup, '
    if 'restore' in report: mode+='restore cache sweep, '
    if 'paths' in report: mode+='restore file reads, '
    if 'version' in report: mode+='boot and system versions, '
    if 'language' in report: mode+='Darwin notifications and NSLocale, '
    if 'sqlite' in report: mode+='SQLite lookaside and AppSupport cache defaults, '
    if 'io' in report: mode+='launch queue and process I/O policy, '
    if 'users' in report: mode+='SB_STARTUP and UserManagement mode branches, '
    if 'priority' in report: mode+='BaseBoard UI priority and XNU policy readback, '
    elif 'defaults' in report: mode+='SpringBoard defaults and transactions branch, '
    elif 'sb_entry' in report: mode+='relocated SpringBoard entry to first pool, '
    if 'properties' in report: mode+='matched SpringBoard property bodies, '
    if 'ivars' in report: mode+='ivar layouts and designated initializers, '
    if 'endpoints' in report: mode+='XPC endpoints and named reconnection, '
    if 'values' in report: mode+='XPC values and service connections, '
    if 'xpc_data' in report: mode+='XPC data round trips, '
    if 'buffers' in report: mode+='dispatch data, Mach mapping and async reads, '
    if 'scheduling' in report: mode+='target queues, QoS, sync and timer reset, '
    if 'queues' in report: mode+='concurrent replies and dispatch sources, '
    if 'channel' in report: mode+='Mach channel request, reply and cancellation, '
    if 'frameworks' in report: mode+='libxpc and CoreFoundation import audit, '
    if 'rpc' in report: mode+='asynchronous dictionary RPC and restart, '
    if 'runloop' in report: mode+='kqueue timers and Mach events, '
    if 'mainqueue' in report: mode+='ARC callbacks and main queue, '
    if 'blocks' in report: mode+='Apple Blocks and dispatch_once, '
    if 'dispatch' in report: mode+='Apple libdispatch submissions and groups, '
    return mode+('ARM64 classes' if name=='baseline' else 'ARM64e constructors')


def run(lab,work,reuse=False,apple=False,callbacks=False,libraries=False,threads=False,sync=False,dispatch=False,blocks=False,mainqueue=False,runloop=False,rpc=False,frameworks=False,channel=False,queues=False,scheduling=False,buffers=False,xpc_data=False,values=False,endpoints=False,objects=False,transfer=False,registry=False,strings=False,syscalls=False,objc_runtime=False,tagged=False,methods=False,lookup=False,instances=False,ivars=False,properties=False,sb_entry=False,defaults=False,priority=False,users=False,io=False,sqlite=False,language=False,version=False,paths=False,restore=False,migration=False,wallpaper=False,snapshots=False,chrono=False,uikit=False,events=False,workspace=False,composition=False,controller=False,splash=False,buttons=False,restart=False,appearance=False,preferences=False,policy=False,alerts=False,notification_center=False,scene_space=False,scene_holder=False,visibility=False,scene_queue=False,root_layout=False,root_init=False,teardown=False,weak_table=False,trait_lookup=False,auto_init=False,lifetime=False,construct=False,scene_assistant=False,delegate_context=False,extended_srgb=False,colour_store=False,animation_registry=False):
    disk,report=reference(lab,work,apple,callbacks,libraries,threads,sync,dispatch,blocks,mainqueue,runloop,rpc,frameworks,channel,queues,scheduling,buffers,xpc_data,values,endpoints,objects,transfer,registry,strings,syscalls,objc_runtime,tagged,methods,lookup,instances,ivars,properties,sb_entry,defaults,priority,users,io,sqlite,language,version,paths,restore,migration,wallpaper,snapshots,chrono,uikit,events,workspace,composition,controller,splash,buttons,restart,appearance,preferences,policy,alerts,notification_center,scene_space,scene_holder,visibility,scene_queue,root_layout,root_init,teardown,weak_table,trait_lookup,auto_init,lifetime,construct,scene_assistant,delegate_context,extended_srgb,colour_store,animation_registry)
    tree=work.parent/'xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Experimental kernel tree')
    results=[]
    for name in MATRIX:
        root=stage(lab,work/name,name,report,reuse)
        if controller:
            # Catch a shifted instruction binding before either profile boots.
            import entry_model
            entry_model.verify_binary(lab,work/name/'build/dyld',
                entry_model.inputs(lab,work,report),defaults_model.plan(lab,report,name))
        results.append(f'{name} root SHA-256 {digest(root)}')
        efi=package(lab,work,name,root,virtio_disk=True)
        results.append(f'{name} EFI SHA-256 {digest(efi)}')
    if frameworks: fw.compare(lab,work,report,MATRIX)
    (work/'reference.json').write_text(json.dumps(report,indent=2)+'\n')
    for name,cpus in MATRIX.items():
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        results.extend(run_profiles(lab,efi,work,name,cpus,lambda t:check(t,name,report,reuse),
                                    disk=disk,seconds=180,capture=workspace))
        need(f'{name} disk SHA-256 {DISK_SHA}' in results,'Unexpected disk')
    (work/'summary.log').write_text('\n'.join(results)+'\n')


# Each successive layout mode includes all earlier startup stages.
MODES={'':'layout','--reuse':'reuse','--libkernel':'apple-init','--callbacks':'apple-callbacks',
       '--libraries':'apple-libs','--threads':'apple-threads','--sync':'apple-sync',
       '--dispatch':'apple-dispatch','--blocks':'apple-blocks','--mainqueue':'apple-mainqueue',
       '--runloop':'apple-runloop','--rpc':'apple-rpc','--frameworks':'apple-frameworks',
       '--channel':'apple-mach-channel','--queues':'apple-mach-queues',
       '--scheduling':'apple-scheduling','--data':'apple-data','--xpc-data':'apple-xpc-data',
       '--xpc-values':'apple-xpc-values','--xpc-endpoints':'apple-xpc-endpoints',
       '--xpc-objects':'apple-xpc-objects','--xpc-transfer':'apple-xpc-transfer',
       '--bootstrap':'apple-bootstrap','--strings':'apple-strings','--system':'apple-system',
       '--objc-runtime':'apple-objc-runtime','--tagged':'apple-tagged','--methods':'apple-methods','--lookup':'apple-lookup',
       '--instances':'apple-instances','--ivars':'apple-ivars','--properties':'apple-properties','--sb-entry':'apple-sb-entry','--sb-defaults':'apple-sb-defaults',
       '--sb-priority':'apple-sb-priority','--sb-users':'apple-sb-users','--sb-io':'apple-sb-io','--sb-sqlite':'apple-sb-sqlite','--sb-language':'apple-sb-language','--sb-version':'apple-sb-version','--sb-path':'apple-sb-path','--sb-restore':'apple-sb-restore',
       '--sb-migration':'apple-sb-migration','--sb-wallpaper':'apple-sb-wallpaper','--sb-snapshots':'apple-sb-snapshots','--sb-chrono':'apple-sb-chrono','--sb-uikit':'apple-sb-uikit','--sb-events':'apple-sb-events','--sb-workspace':'apple-sb-workspace','--sb-composition':'apple-sb-composition','--sb-controller':'apple-sb-controller','--sb-splash':'apple-sb-splash','--sb-buttons':'apple-sb-buttons','--sb-restart':'apple-sb-restart','--sb-appearance':'apple-sb-appearance','--sb-preferences':'apple-sb-preferences','--sb-policy':'apple-sb-policy','--sb-alerts':'apple-sb-alerts','--sb-notifications':'apple-sb-notifications',
       '--sb-scene-space':'apple-sb-scene-space','--sb-scene-holder':'apple-sb-scene-holder',
       '--sb-visibility':'apple-sb-visibility','--sb-scene-queue':'apple-sb-scene-queue',
       '--sb-root-layout':'apple-sb-root-layout','--sb-root-init':'apple-sb-root-init',
       '--sb-teardown':'apple-sb-teardown','--sb-weak-table':'apple-sb-weak-table',
       '--sb-trait-lookup':'apple-sb-trait-lookup',
       '--sb-auto-init':'apple-sb-auto-init',
       '--sb-lifetime':'apple-sb-lifetime',
       '--sb-construct':'apple-sb-construct',
       '--sb-scene-assistant':'apple-sb-scene-assistant',
       '--sb-delegate-context':'apple-sb-delegate-context',
       '--sb-extended-srgb':'apple-sb-extended-srgb',
       '--sb-colour-store':'apple-sb-colour-store',
       '--sb-animation-registry':'apple-sb-animation-registry'}


def options(argv):
    need(len(argv) in (2,3),'Expected lab and optional mode')
    flag=argv[2] if len(argv)==3 else ''
    need(flag in MODES,'Unknown layout mode')
    lab=Path(argv[1]).resolve()
    level=list(MODES).index(flag)
    return (lab,lab/'storage-lab/pac-kernel'/MODES[flag],
            *(level>=i for i in range(1,len(MODES))))


if __name__=='__main__':
    os.umask(0o077)
    run(*options(sys.argv))
