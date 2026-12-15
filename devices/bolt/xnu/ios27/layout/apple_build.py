"""Build and identify the local XNU libkernel initialization objects."""
import hashlib, shutil, subprocess
from pathlib import Path

here=Path(__file__).resolve().parent/'libkernel'
SOURCES={
    'mach/mach_init.c':'c863331a3847598ce6ddee9d26a7bcc1ea48d2559a20ebef5e9f4fa1e3d03a78',
    'wrappers/_libkernel_init.c':'de500c8ca5ed2d44523386f29ddbbb39953557b36e2754edd5956c7471d98a9b',
    'wrappers/init_cpu_capabilities.c':'887e0fd2f5684642735e07fc66404d4cb463ca21bc31a349d4d65e03572a5704',
    'wrappers/_libkernel_init.h':'24d596eb5bb48b918d3ce2c3b8e411a6528af010a2e5ea7da868e0d88f57671a',
}

CALLBACK_SOURCES={
    'wrappers/_libc_funcptr.c':'15f4140a70b2a09b0ed3575cdda1d1f26653c0eb5c87e5f52b064db58dd27309',
    'wrappers/string/strings.h':'d13e51b7dede0d3f67d625853d9b4ecc8337c9d51aa51e6392c1f60afe2abb52',
    'os/tsd.h':'c4db9e6399fb21de1e7368c53b6b22efc5325eff9976f2b5574efae18aec1164',
}
WRAPPERS=('malloc','free','realloc','reallocf','malloc_type_malloc','malloc_type_realloc',
          'malloc_type_free','_pthread_set_self','pthread_current_stack_contains_np','_pthread_clear_qos_tsd')


LIB_SOURCES={
    'libmalloc/src/early_malloc.c':'9f6832af58ac49b33cc77b79d9839393743d37f5a9129f178563858ddf9ad691',
    'libmalloc/src/early_malloc.h':'4b1afe32853d1290efe70e81b1d970fc401fe2b3e73b60be45c95de32988c4df',
    'libpthread/src/pthread_tsd.c':'3722b5cac4f5ec6d61b729d68e97682fe70bb0a25425f8728eec77a148d91d2f',
}


THREAD_SOURCES={
    'libpthread/src/pthread.c':'4d5b8910f4870f26e84f2f430dd854c3fb491c553d5099f9b435ba1111aac894',
    'libpthread/src/pthread_cancelable.c':'982676f930ec0d7a3feb6279d653c8dd431ddd6b35be52b242169140bb214fda',
}

# Inclusive ranges in libpthread-514.100.2, including each source's notices.
# Keep the pinned bodies intact and supply the surrounding private ABI locally.
SECTIONS={
    'pthread_cancelable.c':[(1,50),(69,90),(166,183),(230,401),(405,428)],
    'pthread.c':[(1,50),(234,243),(690,704),(726,864),(1432,1550),(1658,1692),(868,889)],
}


SYNC_SOURCES={
    'libpthread/src/pthread_mutex.c':'28e355c987bcde9db2bc001933fd543b925a395344aedf7b029b79069b6744f3',
    'libpthread/src/pthread_cond.c':'1ae8db5b479ad2a7314fc5c5d61b765a0a88be5c9521a2db64448f40b1232a0b',
    'libmalloc/src/malloc.c':'756266669e8251f475d8939a3770f4d430b644104b9f3cb65460c71edea94ec6',
}
SYNC_SECTIONS={
    'pthread_mutex.c':[(1,51),(1032,1222)],
    'pthread_cond.c':[(1,49),(61,71),(93,98),(106,108),(461,550),(569,574),(665,761)],
    'malloc.c':[(1,22),(1462,1466),(2175,2207),(2262,2291),(2356,2437),
                (2459,2467),(2558,2577),(3352,3402)],
}


DISPATCH_SOURCES={
    'libdispatch/src/queue.c':'c736ba73ead4490357e4b29b049d555aa0b55e35b758eba77152c6866fec9231',
    'libdispatch/src/inline_internal.h':'0e98484cb3132f40529585fdd8a48315e50e9f36a43afc2e6168b288715b4b8a',
    'libdispatch/src/semaphore.c':'e3ce548077d1bdfc57f733b423af37930f5f89e154edfafef964e35662598b2d',
    'libdispatch/src/semaphore_internal.h':'f0111e9d2ee0c58d020aae583884a058ac4222969c462fd593e47c90241393c8',
}
# libdispatch-1415.100.11. Keep notices, MPSC primitives, continuation
# setup and invocation, function submissions, semaphore and group logic.
DISPATCH_SECTIONS={
    'queue.c':[(1,19),(741,769),(885,907)],
    'inline_internal.h':[(1,19),(1620,1706),(1724,1737),(2619,2632),(2766,2783),(2808,2821)],
    'semaphore.c':[(1,19),(29,49),(83,171),(208,359),(372,393)],
    'semaphore_internal.h':[(1,19),(66,72),(84,96)],
}


BLOCK_SOURCES={
    'libclosure/runtime.cpp':'8ff355f2342cf0ea0ed77c45c2b79f05df23b3803227d0ededb88baf55b3425a',
    'libclosure/Block.h':'c1f75e3d4d3b06d7ffbd50697666c874236d269e30307e303609d71f2269bdd9',
    'libclosure/Block_private.h':'ddb79aa1f1e52cf49307c23579465e9a4bf499735279ccce9d1299015d1a8436',
    'libclosure/data.c':'22e7218c7b27e7b7830bfe8e6aecce53658b9e48b24ad8926d0fe2488f27ec18',
    'libdispatch/src/once.c':'c7f38fbbd7503a5acc9a309630fabb0104dbcded77692caeb9ae9661a16ba0e4',
    'libdispatch/src/init.c':'f12211cd82a6c7ce76ae8013accd549f77af3b2c945846a382d358baf4aca497',
    'libdispatch/src/shims/lock.h':'ad16fa29b1bd62d410f86cc73c36f191afabc1375ec8eed731c98d62937d3d20',
    'libdispatch/src/shims/lock.c':'2329e20f802a3ba339c7a86bf60723a28a697c44bd1a603af9687ba8408fdea0',
}
# Keep the upstream headers. Supply the three RR2 pointer slots at runtime.
BLOCK_SECTIONS={
    'runtime.cpp':[(1,124),(128,1261)],
    'queue.c':DISPATCH_SECTIONS['queue.c']+[(917,928)],
    'inline_internal.h':DISPATCH_SECTIONS['inline_internal.h']+[(2785,2806)],
    'init.c':[(1,19),(1511,1517)],
    'once.c':[(1,19),(23,71)],
    'lock.h':[(1,19),(645,650),(653,654),(674,695)],
    'lock.c':[(1,19),(649,705)],
}


def thread_sections(staged,write=False,sync=False,dispatch=False,blocks=False):
    sections=SECTIONS|SYNC_SECTIONS if sync else SECTIONS
    if dispatch: sections=sections|DISPATCH_SECTIONS
    if blocks: sections=sections|BLOCK_SECTIONS
    for file,ranges in sections.items():
        lines=(staged/file).read_bytes().splitlines(keepends=True)
        data=b''.join(f'#line {a} "{file}"\n'.encode()+b''.join(lines[a-1:b])+b'\n'
                      for a,b in ranges)
        output=staged/(file+'.inc')
        if write: output.write_bytes(data)
        if output.read_bytes()!=data: raise ValueError('Changed Apple sections '+file)


def library_inputs(lab,staged=None,threads=False,sync=False,dispatch=False,blocks=False):
    inputs=LIB_SOURCES|THREAD_SOURCES if threads else LIB_SOURCES
    if sync: inputs=inputs|SYNC_SOURCES
    if dispatch: inputs=inputs|DISPATCH_SOURCES
    if blocks: inputs=inputs|BLOCK_SOURCES
    for file,expected in inputs.items():
        source=lab/'xnu-12377-hakios-deps'/file if staged is None else staged/Path(file).name
        if hashlib.sha256(source.read_bytes()).hexdigest()!=expected:
            raise ValueError('Changed Apple library input '+str(source))
    return inputs


def provenance(lab,callbacks=False):
    source=lab/'xnu-12377-hakios/libsyscall'
    inputs=SOURCES|CALLBACK_SOURCES if callbacks else SOURCES
    for file,expected in inputs.items():
        if hashlib.sha256((source/file).read_bytes()).hexdigest()!=expected:
            raise ValueError('Changed XNU libkernel input '+file)
    return inputs

def cache_reference(cache,audit):
    system='/usr/lib/libSystem.B.dylib'
    kernel='/usr/lib/system/libsystem_kernel.dylib'
    names=['___libkernel_init','___libkernel_init_late','_mach_init','__mach_fork_child','_host_page_size']
    for name in names:
        if cache.route(system,name,set())!=[('L',kernel)]:
            raise ValueError('Unexpected libSystem reexport '+name)
    queue=[system]
    for library in queue:
        for child,mode in cache.image(library)['dependencies']:
            if child not in cache.images:
                if mode!='weak': raise ValueError('Missing '+child)
            elif child not in queue:
                queue.append(child)
    meta=audit.startup_probe(cache,queue)
    if (len(queue),meta['with_offsets'],meta['offsets'],meta['classes'],meta['categories'])!=(42,4,5,64,0):
        raise ValueError('Unexpected libSystem startup metadata')
    return dict(images=queue,metadata=meta,provider=kernel,exports=names)


def error_table():
    """Local Darwin messages, packed without pre-relocation pointers."""
    import os
    data=bytearray()
    offsets=[]
    for code in range(108):
        offsets.append(len(data))
        data+=os.strerror(code).encode('utf8')+b'\0'
    return ('static const char error_text[]={'+','.join(map(str,data))+'};\n'
            'static const unsigned short error_offsets[]={'+','.join(map(str,offsets))+'};\n')


def build(lab,out,name,callbacks=False,libraries=False,threads=False,sync=False,dispatch=False,blocks=False,mainqueue=False,runloop=False,rpc=False,channel=False,queues=False,scheduling=False,buffers=False,xpc_data=False,values=False,endpoints=False,objects=False,transfer=False,registry=False,strings=False,syscalls=False,objc_runtime=False,tagged=False,lookup=False,instances=False,ivars=False,properties=False,sb_entry=False,defaults=False,priority=False,users=False,io=False,sqlite=False,language=False,version=False,paths=False,restore=False,migration=False,wallpaper=False,snapshots=False,chrono=False,uikit=False,events=False,workspace=False,composition=False,controller=False,splash=False,buttons=False,restart=False,appearance=False,preferences=False,policy=False,alerts=False,notification_center=False,scene_space=False,scene_holder=False,visibility=False,scene_queue=False,root_layout=False,root_init=False,teardown=False,weak_table=False,trait_lookup=False,auto_init=False,lifetime=False,construct=False,scene_assistant=False,delegate_context=False,extended_srgb=False,colour_store=False,animation_registry=False,home=False):
    xnu=lab/'xnu-12377-hakios'
    src=xnu/'libsyscall'
    sdk=lab/'xnu-12377-hakios-deps/sdk/iPhoneOS16.5.xnu.sdk'
    arch='arm64' if name=='baseline' else 'arm64e'
    target=['-target',arch+'-apple-ios16.5','-isysroot',sdk]
    opts=[*target,'-ffreestanding','-O2',
          '-fno-stack-protector','-fno-builtin','-DPRIVATE','-DLIBSYSCALL_INTERFACE',
          '-idirafter',xnu/'osfmk','-idirafter',xnu/'bsd','-include',here/'abi.h',
          '-I',src/'wrappers/spawn','-I',src/'wrappers','-I',lab/'hakios/tools/qemu-init']
    archive_objects=[]
    provenance(lab,callbacks)
    units=[*(src/f for f in SOURCES if f.endswith('.c')),here/'bridge.c']
    if callbacks:
        opts.append('-DAPPLE_CALLBACKS')
        units.append(here/'callbacks.c')
        # Only link the ten required Apple wrappers. The rest of this translation
        # unit expects libplatform and voucher tables outside this bootstrap.
        clang=lab/'bin/clang'
        wrapper_src=src/'wrappers/_libc_funcptr.c'
        if syscalls:
            # Only change visibility of these five pinned wrapper definitions.
            text=wrapper_src.read_text()
            for func in ('malloc','free','realloc','malloc_type_malloc','malloc_type_realloc'):
                decl='void' if func=='free' else 'void *'
                header=f'__attribute__((visibility("hidden")))\n{decl}\n{func}('
                if text.count(header)!=1: raise ValueError('Unexpected declaration '+func)
                text=text.replace(header,header.replace('"hidden"','"default"'))
            wrapper_src=out/'public_alloc.c'
            wrapper_src.write_text(text)
        subprocess.run([clang,*opts,'-I',src/'wrappers/string','-D_FORTIFY_SOURCE=0',
                        '-emit-llvm','-c',wrapper_src,'-o','wrappers.bc'],cwd=out,check=True)
        subprocess.run([lab/'bin/llvm-extract',*('--func='+f for f in WRAPPERS),
                        'wrappers.bc','-o','selected.bc'],cwd=out,check=True)
        subprocess.run([clang,*target,'-c','selected.bc','-o','selected.o'],cwd=out,check=True)
        archive_objects.append('selected.o')
    if libraries:
        if not callbacks: raise ValueError('Library suite needs libkernel callbacks')
        opts.append('-DAPPLE_LIBS')
        # Stage just the selected sources so internal.h is the lab adapter.
        staged=out/'apple-src'
        staged.mkdir(exist_ok=True)
        for path in library_inputs(lab,threads=threads,sync=sync,dispatch=dispatch,blocks=blocks):
            shutil.copyfile(lab/'xnu-12377-hakios-deps'/path,staged/Path(path).name)
        library_inputs(lab,staged,threads,sync,dispatch,blocks)
        if threads:
            opts.append('-DAPPLE_THREADS')
            thread_sections(staged,write=True,sync=sync,dispatch=dispatch,blocks=blocks)
        if sync:
            if not threads: raise ValueError('Sync suite needs Apple threads')
            opts.append('-DAPPLE_SYNC')
        if dispatch:
            if not sync: raise ValueError('Dispatch suite needs worker synchronization')
            opts.append('-DAPPLE_DISPATCH')
        if blocks:
            if not dispatch: raise ValueError('Blocks suite needs dispatch')
            opts.append('-DAPPLE_BLOCKS')
            common=[*target,'-ffreestanding','-O2','-fno-stack-protector','-fno-builtin',
                    '-I',staged,'-fblocks','-Werror']
            for unit,flags in [
                (staged/'data.c',[]),
                (here/'libs/closure.cpp',['-std=c++17','-fno-exceptions','-fno-rtti','-DNDEBUG',
                                          '-Wno-nontrivial-memcall','-DBLOCK_SMALL_DESCRIPTOR_SUPPORTED=1']),
                (here/'libs/blocks_client.m',['-fno-objc-arc','-fno-objc-exceptions','-fno-exceptions',
                                              '-Xclang','-fsmall-block-descriptors'])]:
                obj=unit.stem+'.o'
                subprocess.run(['/usr/bin/clang',*common,*flags,'-c',unit,'-o',obj],cwd=out,check=True)
                archive_objects.append(obj)
        if mainqueue:
            if not blocks: raise ValueError('Main queue suite needs Blocks')
            opts.append('-DAPPLE_MAINQUEUE')
            for unit,flags in [
                ('main_client.m',['-fobjc-arc','-fno-objc-exceptions','-fno-exceptions',
                                  '-Xclang','-fsmall-block-descriptors']),
                ('main_helpers.S',(['-DLAB_OBJC_RUNTIME'] if objc_runtime else [])+(['-DLAB_TEARDOWN'] if teardown else []))]:
                obj=Path(unit).stem+'.o'
                subprocess.run(['/usr/bin/clang',*common,*flags,'-c',here/'libs'/unit,'-o',obj],
                               cwd=out,check=True)
                archive_objects.append(obj)
        if runloop:
            if not mainqueue: raise ValueError('Event loop needs the main queue')
            opts.append('-DAPPLE_RUNLOOP')
        if rpc:
            if not runloop: raise ValueError('RPC needs the event loop')
            opts.append('-DLAB_RPC')
        if channel:
            if not rpc: raise ValueError('Mach channel requires the scale service')
            opts.append('-DLAB_CHANNEL')
        if queues:
            if not channel: raise ValueError('Reply queues need Mach channel')
            opts.append('-DLAB_QUEUES')
        if scheduling:
            if not queues: raise ValueError('Scheduling requires dispatch queues')
            opts.append('-DLAB_SCHEDULING')
        if buffers:
            if not scheduling: raise ValueError('Data requires scheduling')
            opts.append('-DLAB_DATA')
        if xpc_data:
            if not buffers: raise ValueError('XPC data requires dispatch data')
            opts.append('-DLAB_XPC_DATA')
        if values:
            if not xpc_data: raise ValueError('XPC values require XPC data')
            opts.append('-DLAB_VALUES')
        if endpoints:
            if not values: raise ValueError('XPC endpoints require XPC values')
            opts.append('-DLAB_ENDPOINTS')
        if objects:
            if not endpoints: raise ValueError('XPC objects require endpoint callbacks')
            opts.append('-DLAB_OBJECTS')
        if transfer:
            if not objects: raise ValueError('XPC transfer requires reply dictionaries')
            opts.append('-DLAB_TRANSFER')
        if registry:
            if not transfer: raise ValueError('Bootstrap requires the XPC transfer workload')
            opts.append('-DLAB_REGISTRY')
        if strings:
            if not registry: raise ValueError('String tests require the cumulative registry suite')
            (out/'darwin_errors.inc').write_text(error_table())
            opts.extend(['-DLAB_STRINGS','-I',str(out)])
        if syscalls:
            if not strings: raise ValueError('System tests require strings')
            opts.append('-DLAB_SYSTEM')
        if objc_runtime:
            if not syscalls: raise ValueError('Objective-C runtime needs system tests')
            opts.append('-DLAB_OBJC_RUNTIME')
            subprocess.run(['/usr/bin/clang',*common,'-fno-objc-arc','-fno-objc-exceptions','-fno-exceptions',
                            '-c',here/'libs/objc_client.m','-o','objc_client.o'],cwd=out,check=True)
            archive_objects.append('objc_client.o')
        if tagged:
            if not objc_runtime: raise ValueError('Tagged objects need Objective-C')
            opts.append('-DLAB_TAGGED')
        if lookup:
            if not tagged: raise ValueError('Cache dispatch needs tagged objects')
            opts.append('-DLAB_LOOKUP')
        if instances:
            if not lookup: raise ValueError('Proxy instances need cache dispatch')
            opts.append('-DLAB_INSTANCES')
            subprocess.run(['/usr/bin/clang',*common,'-fno-objc-arc','-fno-objc-exceptions','-fno-exceptions',
                            '-c',here/'libs/instance_client.m','-o','instance_client.o'],cwd=out,check=True)
            archive_objects.append('instance_client.o')
        if ivars:
            if not instances: raise ValueError('Custom initialization requires proxy instances')
            opts.append('-DLAB_IVARS')
            subprocess.run(['/usr/bin/clang',*common,'-fno-objc-arc','-fno-objc-exceptions','-fno-exceptions',
                            '-c',here/'libs/ivar_client.m','-o','ivar_client.o'],cwd=out,check=True)
            archive_objects.append('ivar_client.o')
        if properties:
            if not ivars: raise ValueError('Properties require field layouts')
            opts.append('-DLAB_PROPERTIES')
            subprocess.run(['/usr/bin/clang',*common,'-fno-objc-arc','-fno-objc-exceptions','-fno-exceptions',
                            '-c',here/'libs/property_client.m','-o','property_client.o'],cwd=out,check=True)
            subprocess.run(['/usr/bin/clang',*target,'-c','property_bodies.s','-o','property_bodies.o'],cwd=out,check=True)
            archive_objects.extend(['property_client.o','property_bodies.o'])
        if sb_entry:
            if not properties: raise ValueError('Startup prefix requires property suite')
            subprocess.run(['/usr/bin/clang',*target,'-c','entry_path.s','-o','entry_path.o'],cwd=out,check=True)
            archive_objects.append('entry_path.o')
            opts.append('-DLAB_SB_ENTRY')
        if defaults:
            if not sb_entry: raise ValueError('Defaults require startup prefix')
            opts.append('-DLAB_DEFAULTS')
        if priority:
            if not defaults: raise ValueError('UI priority requires defaults')
            opts.append('-DLAB_PRIORITY')
        if users:
            if not priority: raise ValueError('UserManagement requires UI priority')
            opts.append('-DLAB_USERS')
        if io:
            if not users: raise ValueError('I/O path requires UserManagement')
            opts.append('-DLAB_IO')
        if sqlite:
            if not io: raise ValueError('SQLite requires the launch queue and I/O path')
            opts.append('-DLAB_SQLITE')
        if language:
            if not sqlite: raise ValueError('Language path requires SQLite')
            opts.append('-DLAB_LANGUAGE')
        if version:
            if not language: raise ValueError('Version path requires language')
            opts.append('-DLAB_VERSION')
        if paths:
            if not version: raise ValueError('Restore path requires version')
            opts.append('-DLAB_PATHS')
        if restore:
            if not paths: raise ValueError('Cache sweep requires restore paths')
            opts.append('-DLAB_RESTORE')
        if migration:
            if not restore: raise ValueError('Container migration requires the restore sweep')
            opts.append('-DLAB_MIGRATION')
        if wallpaper:
            if not migration: raise ValueError('Wallpaper requires the container workload')
            opts.append('-DLAB_WALLPAPER')
        if snapshots:
            if not wallpaper: raise ValueError('Snapshots require the wallpaper workload')
            opts.append('-DLAB_SNAPSHOTS')
        if chrono:
            if not snapshots: raise ValueError('Chrono requires the restore write workload')
            opts.append('-DLAB_CHRONO')
        if uikit:
            if not chrono: raise ValueError('UIKit requires Chrono')
            opts.append('-DLAB_UIKIT')
        if events:
            if not uikit: raise ValueError('Events require UIKit')
            opts.append('-DLAB_EVENTS')
        if workspace:
            if not events: raise ValueError('Workspace requires events')
            opts.append('-DLAB_WORKSPACE')
            if home: opts.append('-DLAB_HOME')
        if composition:
            if not workspace: raise ValueError('Composition requires workspace')
            opts.append('-DLAB_COMPOSITION')
        if controller:
            if not composition: raise ValueError('Controller requires composition')
            opts.append('-DLAB_CONTROLLER')
        if splash:
            if not controller: raise ValueError('Splash requires controller')
            opts.append('-DLAB_SPLASH')
        if buttons:
            if not splash: raise ValueError('Buttons requires splash')
            opts.append('-DLAB_BUTTONS')
        if restart:
            if not buttons: raise ValueError('Restart requires buttons')
            opts.append('-DLAB_RESTART')
        if appearance:
            if not restart: raise ValueError('Appearance requires restart')
            opts.append('-DLAB_APPEARANCE')
        if preferences:
            if not appearance: raise ValueError('Preferences requires appearance')
            opts.append('-DLAB_PREFERENCES')
        if policy:
            if not preferences: raise ValueError('Policy requires preferences')
            opts.append('-DLAB_POLICY')
        if alerts:
            if not policy: raise ValueError('Alerts requires policy')
            opts.append('-DLAB_ALERTS')
        if notification_center:
            if not alerts: raise ValueError('Notification center requires alerts')
            opts.append('-DLAB_NOTIFICATION_CENTER')
        if scene_space:
            if not notification_center or home: raise ValueError('Separate scene check requires notifications')
            opts.append('-DLAB_SCENE_SPACE')
        if scene_holder:
            if not scene_space: raise ValueError('Scene holder requires coordinate space')
            opts.append('-DLAB_SCENE_HOLDER')
        if visibility:
            if not scene_holder or home: raise ValueError('Visibility requires isolated scene holder test')
            opts.append('-DLAB_VISIBILITY')
        if scene_queue:
            if not visibility: raise ValueError('Scene queue requires the visibility test')
            opts.append('-DLAB_SCENE_QUEUE')
        if root_layout:
            if not scene_queue or home: raise ValueError('Root layout requires isolated queue test')
            opts.append('-DLAB_ROOT_LAYOUT')
        if root_init:
            if not root_layout or home: raise ValueError('Root init needs the isolated layout regression')
            opts.append('-DLAB_ROOT_INIT')
        if teardown:
            if not root_init or home: raise ValueError('Teardown needs the isolated UIKit class test')
            opts.append('-DLAB_TEARDOWN')
        if weak_table:
            if not teardown or home: raise ValueError('Weak table needs teardown registration')
            opts.append('-DLAB_WEAK_TABLE')
        if trait_lookup:
            if not weak_table or home: raise ValueError('Trait lookup requires the base initializer')
            opts.append('-DLAB_TRAIT_LOOKUP')
        if auto_init:
            if not trait_lookup or home: raise ValueError('Automatic initialization needs trait lookup')
            opts.append('-DLAB_AUTO_INIT')
        if lifetime:
            if not auto_init or home: raise ValueError('Controller lifetime needs auto init')
            opts.append('-DLAB_CONTROLLER_LIFETIME')
        if construct:
            if not lifetime or home: raise ValueError('Construction needs controller lifetime')
            opts.append('-DLAB_CONSTRUCT')
        if scene_assistant:
            if not construct or home: raise ValueError('Scene assistant needs controller construction')
            opts.append('-DLAB_SCENE_ASSISTANT')
        if delegate_context:
            if not scene_assistant or home: raise ValueError('Delegate context needs scene assistant')
            opts.append('-DLAB_DELEGATE_CONTEXT')
        if extended_srgb:
            if not delegate_context or home: raise ValueError('Extended sRGB needs the UIView boundary')
            opts.append('-DLAB_EXTENDED_SRGB')
        if colour_store:
            if not extended_srgb or home: raise ValueError('Colour store needs extended sRGB')
            opts.append('-DLAB_COLOUR_STORE')
        if animation_registry:
            if not colour_store or home: raise ValueError('Animation registry needs UIKit colour storage')
            opts.append('-DLAB_ANIMATION_REGISTRY')
        pthread=here/'libs/lifecycle.c' if threads else staged/'pthread_tsd.c'
        sources=[here/'libs/arena.c',pthread]
        if sync: sources.append(here/'libs/zones.c')
        if strings: sources.extend([here/'libs/byte_strings.c',here/'libs/byte_strings_lab.c'])
        if syscalls: sources.extend([here/'libs/system_api.c',here/'libs/system_lab.c'])
        if objc_runtime: sources.extend([here/'libs/objc_runtime.c',here/'libs/objc_lab.c'])
        if tagged: sources.extend([here/'libs/tagged.c',here/'libs/tagged_lab.c'])
        if lookup: sources.append(here/'libs/cache_dispatch.c')
        if instances: sources.extend([here/'libs/instances.c',here/'libs/instance_lab.c'])
        if ivars: sources.extend([here/'libs/ivars.c',here/'libs/ivar_lab.c'])
        if properties: sources.extend([here/'libs/properties.c',here/'libs/property_lab.c'])
        if sb_entry: sources.append(here/'libs/entry_lab.c')
        if defaults: sources.append(here/'libs/defaults_lab.c')
        if priority: sources.append(here/'libs/priority_lab.c')
        if users: sources.append(here/'libs/user_lab.c')
        if io: sources.append(here/'libs/io_lab.c')
        if sqlite: sources.append(here/'libs/sqlite_lab.c')
        if language: sources.append(here/'libs/language_lab.c')
        if version: sources.append(here/'libs/version_lab.c')
        if paths: sources.append(here/'libs/path_lab.c')
        if workspace:
            from workspace_model import stage_display
            stage_display(lab,staged)
            sources.append(here/'libs/window_display.c')
        for unit in sources:
            obj=unit.stem+'.o'
            flags=['-DLAB_MALLOC'] if unit.name=='arena.c' else []
            if blocks and unit==pthread: flags.append('-fblocks')
            if runloop and unit==pthread: flags.extend(('-Xclang','-fsmall-block-descriptors'))
            # Apple Clang supports the allocator's four-argument __ptrauth.
            subprocess.run(['/usr/bin/clang',*opts,'-Werror','-I',here/'libs','-I',staged,
                            *flags,'-c',unit,'-o',obj],cwd=out,check=True)
            archive_objects.append(obj)
    for unit in units:
        obj=unit.stem+'.o'
        # The upstream PFZ parser assigns uintptr_t to a pointer. Our apple vector is empty.
        flags=['-Wno-error=int-conversion'] if unit.name=='_libkernel_init.c' else ['-Werror']
        subprocess.run([lab/'bin/clang',*opts,*flags,'-c',unit,'-o',obj],cwd=out,check=True)
        archive_objects.append(obj)
    # Rebuild from an empty archive so a prior mode cannot supply extra members.
    (out/'libkernel-start.a').unlink(missing_ok=True)
    subprocess.run([lab/'bin/llvm-ar','rcsD','libkernel-start.a',*archive_objects],cwd=out,check=True)
    return ['libkernel-start.a']

def verify(lab,out,name,callbacks=False,libraries=False,threads=False,sync=False,dispatch=False,blocks=False,mainqueue=False,runloop=False,rpc=False,channel=False,queues=False,scheduling=False,buffers=False,xpc_data=False,values=False,endpoints=False,objects=False,transfer=False,registry=False,strings=False,syscalls=False,objc_runtime=False,tagged=False,lookup=False,instances=False,ivars=False,properties=False,sb_entry=False,defaults=False,priority=False,users=False,io=False,sqlite=False,language=False,version=False,paths=False,restore=False,migration=False,wallpaper=False,snapshots=False,chrono=False,uikit=False,events=False,workspace=False,composition=False,controller=False,splash=False,buttons=False,restart=False,appearance=False,preferences=False,policy=False,alerts=False,notification_center=False,scene_space=False,scene_holder=False,visibility=False,scene_queue=False,root_layout=False,root_init=False,teardown=False,weak_table=False,trait_lookup=False,auto_init=False,lifetime=False,construct=False,scene_assistant=False,delegate_context=False,extended_srgb=False,colour_store=False,animation_registry=False):
    binaries=['linker.lld'] if name=='baseline' else ['dyld']
    if libraries and name=='baseline': binaries.append('dyld')
    required={'___libkernel_init','___libkernel_init_late','_mach_init','__mach_fork_child',
              '_host_page_size','__init_cpu_capabilities','_apple_begin','_apple_fork_check'}
    if callbacks:
        wrappers={'_'+s for s in WRAPPERS}
        required.update(wrappers)
        selected=out/'selected.o'
        table=subprocess.check_output([lab/'bin/llvm-nm','-g','--format=posix',selected],text=True)
        actual={tuple(line.split()[:2]) for line in table.splitlines() if line}
        if actual!={(s,'T') for s in wrappers}|{('__libkernel_functions','U')}:
            raise ValueError('Unexpected Apple wrapper interface')
        if subprocess.check_output([lab/'bin/llvm-ar','p',out/'libkernel-start.a',selected.name])!=selected.read_bytes():
            raise ValueError('Wrapper archive mismatch')
        required.update(('_startup_callbacks','_run_callbacks','_callbacks_intact'))
    if libraries:
        library_inputs(lab,out/'apple-src',threads,sync,dispatch,blocks)
        required.update(('_mfm_initialize','_mfm_alloc','_mfm_free','_mfm_alloc_size',
                         '_pthread_key_create','_pthread_key_delete','_pthread_setspecific',
                         '_pthread_getspecific','_pthread_self','__pthread_tsd_cleanup',
                         '_arena_start','_arena_empty','_arena_last_value','_finish_libraries'))
        if threads:
            thread_sections(out/'apple-src',sync=sync,dispatch=dispatch,blocks=blocks)
            required.update(('_pthread_create','_pthread_join','__pthread_join','_pthread_exit',
                             '__pthread_start','__pthread_terminate','_run_threads'))
        members=['arena.o','lifecycle.o' if threads else 'pthread_tsd.o','callbacks.o']
        if sync:
            members.append('zones.o')
            required.update(('_malloc_zone_malloc','_malloc_zone_calloc','_malloc_zone_realloc',
                             '_malloc_zone_free','_malloc_zone_claimed_address','_malloc_zone_from_ptr',
                             '_malloc_zone_batch_malloc','_malloc_zone_batch_free','_malloc_default_zone',
                             '__pthread_mutex_ulock_lock','__pthread_mutex_ulock_unlock',
                             '_pthread_cond_signal','_pthread_cond_broadcast','_run_sync'))
        if dispatch:
            required.update(('_dispatch_async_f','_dispatch_barrier_async_f','_dispatch_group_create',
                             '_dispatch_group_async_f','_dispatch_group_enter','_dispatch_group_leave',
                             '_dispatch_group_wait','_dispatch_group_notify_f','_dispatch_semaphore_create',
                             '_dispatch_semaphore_signal','_dispatch_semaphore_wait','_run_dispatch'))
        if blocks:
            members.extend(('data.o','closure.o','blocks_client.o'))
            client=out/'blocks_client.o'
            imports=subprocess.check_output([lab/'bin/llvm-nm','-u',client],text=True).split()
            expected={'__Block_object_assign','__Block_object_dispose','__NSConcreteStackBlock',
                      '_dispatch_async','_dispatch_once','_lab_gate','_lab_initialize',
                      '_lab_observe','_objc_msgSend$add:'}
            if set(imports)!=expected:
                raise ValueError('Unexpected Objective-C block client interface')
            required.update(('__Block_copy','__Block_release','__Block_use_RR2','__Block_object_assign',
                             '__Block_object_dispose','_dispatch_async','_dispatch_once','_dispatch_once_f',
                             '_lab_submit','_lab_race','_objc_msgSend$add:'))
        if mainqueue:
            members.extend(('main_client.o','main_helpers.o'))
            imports=set(subprocess.check_output([lab/'bin/llvm-nm','-u',out/'main_client.o'],
                                                text=True).split())
            expected={'__NSConcreteStackBlock','_dispatch_async','_objc_initWeak','_objc_copyWeak',
                      '_objc_destroyWeak','_objc_loadWeakRetained','_objc_msgSend$transform:',
                      '_objc_msgSend$adjust:','_objc_release','_record_event','_wait_for_pump','_finish_pump'}
            registers={f'_objc_release_x{r}' for r in (8,19,20,21,22)}
            registers.update(f'_objc_retain_x{r}' for r in (8,19,24))
            if imports!=expected|registers:
                raise ValueError(('Unexpected ARC interface',imports^(expected|registers)))
            required.update(imports|{'_submit_events','_objc_retain'})
        if runloop:
            required.add('_run_event_loop')
            table=subprocess.check_output([lab/'bin/llvm-nm','-g','--format=posix',out/'lifecycle.o'],
                                          text=True)
            entries={tuple(row.split()[:2]) for row in table.splitlines() if row}
            if not {('_run_event_loop','T'),('__NSConcreteStackBlock','U')}<=entries:
                raise ValueError('Missing event loop or stack block in lifecycle object')
        if rpc:
            required.add('_run_rpc_loop')
            if ('_run_rpc_loop','T') not in entries:
                raise ValueError('Missing RPC loop in lifecycle object')
        if channel:
            defined={symbol for symbol,kind in entries if kind=='T' and symbol.startswith('_dispatch_mach_')}
            if len(defined)!=16 or ('_run_mach_channel','T') not in entries:
                raise ValueError(('Mach channel definitions',sorted(defined)))
            required.update(defined | {'_run_mach_channel'})
        if queues:
            required.add('_run_mach_queues')
        if scheduling:
            required.add('_run_scheduling')
        if buffers:
            required.add('_run_dispatch_data')
        if xpc_data:
            required.add('_run_xpc_data')
        if values:
            required.add('_run_xpc_values')
        if endpoints:
            required.add('_run_xpc_endpoints')
        if objects:
            required.add('_run_xpc_objects')
        if transfer: required.add('_run_xpc_transfer')
        if registry: required.add('_run_bootstrap_lab')
        if strings:
            required.add('_run_byte_strings')
            members.extend(['byte_strings.o','byte_strings_lab.o'])
            if (out/'darwin_errors.inc').read_text()!=error_table():
                raise ValueError('Darwin error table mismatch')
        if syscalls:
            required.add('_run_system_lab')
            members.extend(['system_api.o','system_lab.o'])
        if objc_runtime:
            required.update(('_run_objc_lab','_objc_client','_objc_msgSend','_objc_msgSendSuper2'))
            members.extend(['objc_runtime.o','objc_lab.o','objc_client.o'])
            client=set(subprocess.check_output([lab/'bin/llvm-nm','-u',out/'objc_client.o'],
                                               text=True).split())
            expected={'_objc_msgSend$advance:','_objc_msgSend$total','_objc_autorelease',
                      '_objc_autoreleasePoolPush','_objc_autoreleasePoolPop'}
            if client!=expected: raise ValueError(('Objective-C client imports',client^expected))
            required.update(client|{'_objc_release_x9','_objc_vectors'})
        if tagged:
            required.update(('_run_tagged','_lab_index_classes','__objc_registerTaggedPointerClass'))
            members.extend(['tagged.o','tagged_lab.o'])
        if lookup:
            required.update(('_lab_dispatch_test','_lab_table_find','_lab_proxy_send'))
            members.append('cache_dispatch.o')
            refs=set(subprocess.check_output([lab/'bin/llvm-nm','-u',out/'cache_dispatch.o'],text=True).split())
            if not {'_objc_msgSend','_objc_msgSendSuper2','_lab_table_find'}<=refs:
                raise ValueError('Missing cache dispatch calls')
        if instances:
            members.extend(['instance_client.o','instance_lab.o','instances.o'])
            required.update(('_lab_instance_test','_lab_instance_send','_instance_client','_lab_instance_free'))
            client=set(subprocess.check_output([lab/'bin/llvm-nm','-u',out/'instance_client.o'],text=True).split())
            expected={'_objc_msgSend$'+s for s in ['alloc','init','new','hash','isEqual:','isMemberOfClass:','retainCount']}
            expected.update(('_objc_autorelease','_objc_autoreleasePoolPush','_objc_autoreleasePoolPop',
                             '_objc_retain_x20','_objc_release_x20','_objc_release_x22'))
            if client!=expected: raise ValueError(('Proxy client imports',client^expected))
            required.update(client)
        if ivars:
            members.extend(['ivar_client.o','ivar_lab.o','ivars.o'])
            required.update(('_lab_ivar_test','_lab_field_send','_ivar_client','_lab_find_ivar','_object_setIvar'))
            client=set(subprocess.check_output([lab/'bin/llvm-nm','-u',out/'ivar_client.o'],text=True).split())
            expected={'_objc_msgSend$'+s for s in ['alloc','initWithPrecedence:','initWithType:',
                                                   'initWithX:y:z:','precedence','type','x','y','z']}
            expected.update('_objc_release_x'+str(i) for i in range(19,23))
            if client!=expected: raise ValueError(('Ivar client imports',client^expected))
            required.update(client)
        if properties:
            members.extend(['property_client.o','property_bodies.o','properties.o','property_lab.o'])
            required.update(('_lab_property_test','_lab_property_send','_property_client','_property_bodies',
                             '_class_getProperty','_property_getAttributes','_lab_property_double'))
            client=set(subprocess.check_output([lab/'bin/llvm-nm','-u',out/'property_client.o'],text=True).split())
            expected={'_objc_msgSend$'+s for s in ['count','setCount:','isRestoringIcon','setRestoringIcon:',
                      'failedAutoLaunchCountForVOIP','setFailedAutoLaunchCountForVOIP:',
                      'heartbeatInterval','setHeartbeatInterval:']}
            if client!=expected: raise ValueError(('Property client imports',client^expected))
            required.update(client)
        if sb_entry:
            members.extend(['entry_path.o','entry_lab.o'])
            required.update(('_lab_sb_start','_lab_sb_prefix','_lab_sb_stop','_lab_sb_log',
                             '_lab_entry_test','_lab_pool_checkpoint','_objc_claimAutoreleasedReturnValue',
                             '_objc_retainAutoreleaseReturnValue','_lab_signpost_emit','_lab_kdebug_trace'))
        if defaults:
            members.append('defaults_lab.o')
            required.update(('_lab_local_defaults','_lab_make_local','_lab_make_misc',
                             '_lab_send_local','_lab_send_misc','_lab_send_limits','_lab_transaction_request'))
            if name=='experimental': required.add('_lab_misc_getter')
        if priority:
            members.append('priority_lab.o')
            required.update(('_BSSetMainThreadPriorityFixedForUI','_pthread_set_fixedpriority_self',
                             '_pthread_set_timeshare_self','_proc_setthread_cpupercent',
                             '_lab_priority_worker','_lab_priority_checkpoint','_lab_ui_limit'))
        if users:
            members.append('user_lab.o')
            required.update(('_lab_make_manager','_lab_manager_init','_lab_read_multi','_lab_mode_init',
                             '_lab_is_multi','_lab_startup_emit','_lab_multi_trace'))
            if name=='experimental': required.add('_lab_shared_getter')
        if io:
            members.append('io_lab.o')
            required.update(('_setiopolicy_np','_getiopolicy_np','_lab_iopolicysys','_lab_io_error',
                             '_SBPrepareLaunchSentinelIfNecessary','_lab_submit_launch','_lab_launch_once'))
        if sqlite:
            members.append('sqlite_lab.o')
            required.update(('_sqlite3_config','_CPSqliteSetDefaultPageCacheSize',
                             '_CPSqliteSetDefaultSharedCacheModeEnabledState','_lab_sql_log',
                             '_lab_sql_begin','_lab_sql_result','_lab_sql_summary'))
        if language:
            members.append('language_lab.o')
            required.update(('_CFNotificationCenterGetDarwinNotifyCenter','_CFNotificationCenterAddObserver',
                             '_lab_lang_callback','_lab_language_invoke','_lab_locale_getter','_lab_locale_private',
                             '_lab_lang_enqueue','_lab_language_result','_lab_language_finish'))
        if version:
            members.append('version_lab.o')
            required.update(('_lab_boot_getter','_lab_bind_boot','_lab_make_boot','__CFCopySystemVersionDictionary',
                             '_lab_build_init','_lab_build_compare','_lab_build_destroy','_lab_version_result'))
        if paths:
            members.append('path_lab.o')
            required.update(('_NSSearchPathForDirectoriesInDomains','_lab_first','_lab_components','_lab_join',
                             '_lab_file_string','_lab_file_init','_lab_path_bytes','_lab_build_equal','_lab_path_result'))
        if restore:
            required.update(('_lab_default_manager','_lab_fm_make','_lab_fm_init','_lab_fm_list',
                             '_lab_fm_remove','_lab_compare_threshold','_lab_sweep_result'))
        if migration:
            required.update(('_lab_current_factory','_lab_system_factory','_lab_current_path','_lab_system_path',
                             '_lab_image_get','_lab_image_init','_lab_options','_lab_image_configure',
                             '_lab_image_clear','_lab_image_invoke','_lab_image_enqueue'))
        if wallpaper:
            required.update(('_lab_login','_lab_wall_get','_lab_wall_clear','_lab_wall_disk',
                             '_lab_wall_notify','_lab_wall_leave','_lab_pt_get','_lab_fm_move'))
        if snapshots:
            required.update(('_lab_snap_delete','_lab_snap_system','_lab_snap_legacy','_lab_soft_get',
                             '_lab_alerts','_lab_migrate_defaults','_lab_write_build','_lab_write_restore'))
        if chrono:
            required.update(('_lab_ch_init','_lab_ch_change','_lab_ch_handle','_lab_ch_should','_lab_ch_scan',
                             '_lab_provider_init','_lab_ch_containers','_lab_session_invoke','_lab_early','_lab_host_read'))
        if uikit:
            required.update(('_lab_fb_cfg','_lab_fb_init','_lab_fb_extra','_lab_fb_services',
                             '_lab_uikit','_lab_kit_setup','_lab_kit_resolve','_lab_kit_finish'))
        if events:
            required.update(('_lab_ev_singleton','_lab_ev_init','_lab_ev_run','_lab_ev_callback',
                             '_lab_ev_register','_lab_ev_loop','_lab_ev_pump'))
        if workspace:
            required.update(('_lab_ws_start','_lab_ws_init','_lab_ws_scene','_lab_ws_win',
                             '_lab_ws_visible','_lab_ws_front','_lab_window_present'))
        if extended_srgb:
            required.update(('_lab_create_extended_srgb','_lab_extended_transform'))
        if delegate_context:
            required.add('_lab_delegate_source')
        if scene_assistant:
            required.update(('_lab_scene_send','_lab_check_delegate'))
        if construct:
            required.update(('_lab_scene_read','_objc_autoreleaseReturnValue','_lab_controller_preflight'))
        if lifetime:
            required.update(('_lab_ui_initiate','_lab_test_ui_lifetime','_lab_ui_enqueue_dealloc'))
        if auto_init:
            required.update(('_lab_prepare_class','_lab_test_auto_init'))
        if trait_lookup:
            required.update(('_lab_method_address','_lab_trait_method','_lab_trait_image','_lab_cache_header'))
        if weak_table:
            required.update(('_lab_ca_weak_factory','_lab_hash_slot','_lab_weak_init','_lab_weak_alloc'))
        if teardown:
            required.update(('_lab_register_dealloc','_lab_class_has_dealloc','_lab_test_dealloc','_objc_retain_x22'))
        if root_init:
            required.update(('_lab_ca_start_controller','_lab_ca_start_view','_lab_init_class'))
        if root_layout:
            required.update(('_lab_ca_root_load','_lab_ca_root_init','_lab_ca_root_layout','_lab_root_draw'))
        if scene_queue:
            required.update(('_lab_scene_post','_lab_scene_receive'))
        if visibility:
            required.update(('_lab_window_sample','_lab_visibility_tick'))
        if scene_holder:
            required.update(('_lab_ca_holder_set','_lab_ws_store_holder'))
        if scene_space:
            required.update(('_lab_ca_settings_scene','_lab_ca_effective','_lab_ca_space_init','_lab_ca_space_bounds'))
        if composition:
            required.update(('_lab_ca_arb','_lab_ca_did','_lab_ca_rotation','_lab_ca_add','_lab_ca_commit'))
        if controller:
            required.update(('_lab_st_batch','_lab_st_resolve','_lab_st_controller','_lab_st_handler',
                             '_lab_st_installed','_lab_st_placeholder','_lab_st_lookup'))
        if splash:
            required.update(('_lab_dp_main','_lab_dp_requests','_lab_dp_observer','_lab_dp_start',
                             '_lab_dp_service','_lab_dp_mods','_lab_dp_modifier'))
        if notification_center:
            required.update(('_lab_nc_initialize','_lab_nc_start','_lab_nc_event','_lab_nc_destruct','_lab_nc_done',
                             '_lab_nc_post','_lab_nc_focus','_lab_nc_service','_lab_nc_resolve','_lab_nc_configure',
                             '_lab_nc_suppress','_lab_nc_menu','_lab_nc_state'))
        if alerts:
            required.update(('_lab_ma_coordinator','_lab_ma_system','_lab_ma_items','_lab_ma_queue',
                             '_lab_ma_hold','_lab_ma_transition','_lab_ma_deliver','_lab_ma_activate'))
        if policy:
            required.update(('_lab_gp_policy','_lab_gp_educational','_lab_gp_assertions','_lab_gp_auth',
                             '_lab_gp_lockout','_lab_gp_display','_lab_gp_setup','_lab_gp_update','_lab_gp_cloud'))
        if preferences:
            required.update(('_lab_pf_external','_lab_pf_shared','_lab_pf_controller','_lab_pf_required',
                             '_lab_pf_thermal','_lab_pf_configure','_lab_pf_network','_lab_pf_security'))
        if appearance:
            required.update(('_lab_ap_observer','_lab_ap_start','_lab_ap_receive','_lab_ap_capture',
                             '_lab_ap_layout','_lab_ap_session','_lab_ap_ports','_lab_ap_window'))
        if restart:
            required.update(('_lab_rs_manager','_lab_rs_bind','_lab_rs_locked','_lab_rs_active',
                             '_lab_rs_system','_lab_rs_legacy','_lab_rs_full','_lab_rs_scene'))
        if buttons:
            required.update(('_lab_hb_route','_lab_hb_load','_lab_hb_hidden','_lab_hb_work',
                             '_lab_hb_deliver','_lab_hb_layout'))
        for member in members:
            archived=subprocess.check_output([lab/'bin/llvm-ar','p',out/'libkernel-start.a',member])
            if archived!=(out/member).read_bytes():
                raise ValueError('Library archive mismatch '+member)
    for binary in binaries:
        lines=subprocess.check_output([lab/'bin/llvm-nm','--defined-only',out/binary],text=True)
        symbols={s.split()[-1] for s in lines.splitlines() if s.strip()}
        if required-symbols:
            raise ValueError(('Missing libkernel symbols',binary,required-symbols))
