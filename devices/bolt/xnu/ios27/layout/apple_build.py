"""Build and identify the local XNU libkernel initialization objects."""
import hashlib, subprocess
from pathlib import Path

here=Path(__file__).resolve().parent/'libkernel'
SOURCES={
    'mach/mach_init.c':'c863331a3847598ce6ddee9d26a7bcc1ea48d2559a20ebef5e9f4fa1e3d03a78',
    'wrappers/_libkernel_init.c':'de500c8ca5ed2d44523386f29ddbbb39953557b36e2754edd5956c7471d98a9b',
    'wrappers/init_cpu_capabilities.c':'887e0fd2f5684642735e07fc66404d4cb463ca21bc31a349d4d65e03572a5704',
    'wrappers/_libkernel_init.h':'24d596eb5bb48b918d3ce2c3b8e411a6528af010a2e5ea7da868e0d88f57671a',
}

def provenance(lab):
    source=lab/'xnu-12377-hakios/libsyscall'
    for file,expected in SOURCES.items():
        if hashlib.sha256((source/file).read_bytes()).hexdigest()!=expected:
            raise ValueError('Changed XNU libkernel input '+file)
    return SOURCES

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


def build(lab,out,name):
    xnu=lab/'xnu-12377-hakios'
    src=xnu/'libsyscall'
    sdk=lab/'xnu-12377-hakios-deps/sdk/iPhoneOS16.5.xnu.sdk'
    arch='arm64' if name=='baseline' else 'arm64e'
    opts=['-target',arch+'-apple-ios16.5','-isysroot',sdk,'-ffreestanding','-O2',
          '-fno-stack-protector','-fno-builtin','-DPRIVATE','-DLIBSYSCALL_INTERFACE',
          '-idirafter',xnu/'osfmk','-idirafter',xnu/'bsd','-include',here/'abi.h',
          '-I',src/'wrappers/spawn','-I',src/'wrappers','-I',lab/'hakios/tools/qemu-init']
    objects=[]
    for unit in [*(src/f for f in provenance(lab) if f.endswith('.c')),here/'bridge.c']:
        obj=unit.stem+'.o'
        # The upstream PFZ parser assigns uintptr_t to a pointer. Our apple vector is empty.
        flags=['-Wno-error=int-conversion'] if unit.name=='_libkernel_init.c' else ['-Werror']
        subprocess.run([lab/'bin/clang',*opts,*flags,'-c',unit,'-o',obj],cwd=out,check=True)
        objects.append(obj)
    subprocess.run([lab/'bin/llvm-ar','rcsD','libkernel-start.a',*objects],cwd=out,check=True)
    return ['libkernel-start.a']

def verify(lab,out,name):
    binary=out/('linker.lld' if name=='baseline' else 'dyld')
    lines=subprocess.check_output([lab/'bin/llvm-nm','--defined-only',binary],text=True)
    symbols={s.split()[-1] for s in lines.splitlines() if s.strip()}
    required={'___libkernel_init','___libkernel_init_late','_mach_init','__mach_fork_child',
              '_host_page_size','__init_cpu_capabilities','_apple_begin','_apple_fork_check'}
    if required-symbols:
        raise ValueError(('Missing libkernel symbols',required-symbols))
