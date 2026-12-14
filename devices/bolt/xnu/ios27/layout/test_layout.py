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
import apple_build


def reference(lab,work,apple=False):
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
        report['libkernel']=apple_build.provenance(lab)
        report['system']=apple_build.cache_reference(cache,audit)
    return disk,report


def header(report,reuse=False):
    layout=report['layout']
    # The interpreter must start before any relocations are available.
    # Use inline character arrays instead of a table of absolute pointers.
    return (('#define EXEC_REUSE 1\n' if reuse else '')+
            ('#define APPLE_INIT 1\n' if 'libkernel' in report else '')+
            f'#define LAYOUT_LOW {layout["low"]}ULL\n#define LAYOUT_SPAN {layout["span"]}ULL\n'
            f'#define LAYOUT_GAPS {len(layout["gaps"])}u\n#define TRIE_DIGEST {report["trie_digest"]}ULL\n'
            'static const char roots[][128]={'+','.join(map(json.dumps,report['roots']))+'};\n'
            'static const char entry_name[]='+json.dumps(report['entry'])+';\n')


def payload(name):
    if name=='baseline':
        return 'classes',{'libClasses.dylib':'base.dylib'},57
    files,code,_=scenarios()['base']
    return 'app',files,code


def stage(lab,work,name,report,reuse=False):
    out=work/'build'
    out.mkdir(exist_ok=True,parents=True)
    (out/'launch.h').write_text(header(report,reuse))
    libs=apple_build.build(lab,out,name) if 'libkernel' in report else []
    if name=='baseline': arm64(lab,out,layout=True,startup_libs=libs)
    else: arm64e(lab,out,initializers=True,layout=True,startup_libs=libs)
    if libs: apple_build.verify(lab,out,name)
    program,files,_=payload(name)
    def programs(bindir,call):
        shutil.copy2(out/program,bindir/'linked')
        (bindir/'linked').chmod(0o700)
        if reuse:
            call(lab/'bin/clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
                 '-fno-stack-protector','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',
                 '-c',here/'supervisor.c','-o','supervisor.o')
            call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
                 '-e','_start','supervisor.o','-o',bindir/'supervisor')
            (bindir/'supervisor').chmod(0o700)
    libs={k:out/v for k,v in files.items()}
    return build_root(lab,work,['supervisor' if reuse else 'linked'],programs,
                      helpers=['linked'] if reuse else [],libraries={'dyld':out/'dyld',**libs})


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
    prepared=[f'LAYOUT one span {layout["span"]} gaps {len(layout["gaps"])} guards 2',
              *dyn[:pos],'LAYOUT dependency edges '+edges]
    if 'libkernel' in report:
        fingerprint=report['system']['metadata']['digest']
        prepared[1:1]=[
            f'LIBKERNEL cache 42 images, 5 initializer offsets, 64 class slots, digest {fingerprint}',
            'LIBKERNEL libSystem reexports 5 startup symbols from libsystem_kernel',
            'LIBKERNEL Mach ports verified, pages 16384, repeat init stable',
            'LIBKERNEL fork child refreshed, parent verified']
    if reuse:
        ready=[report['rows'][1].replace('private','shared'),*report['rows'][2:-2],*prepared]
        completed=['REUSE client rechecked after resume',*dyn[pos:],f'REUSE client released after result {code}']
        if 'libkernel' in report: completed.insert(-1,'LIBKERNEL cached ports live after client')
        return ['ARCH supervisor','REUSE mounted 24A446 read only',*ready,'REUSE first exec ready',*ready,
                'REUSE two live execs agree on 103 mappings from 78 files, offset mismatch rejected',
                *completed,'REUSE first exited 57, resuming second',*completed,
                'REUSE second exited 57, restarting alone',*ready,*completed,
                'REUSE fresh exec matched after teardown and exited 57',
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
    return mode+('ARM64 classes' if name=='baseline' else 'ARM64e constructors')


def run(lab,work,reuse=False,apple=False):
    disk,report=reference(lab,work,apple)
    (work/'reference.json').write_text(json.dumps(report,indent=2)+'\n')
    tree=work.parent/'xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Experimental kernel tree')
    results=[]
    for name in MATRIX:
        root=stage(lab,work/name,name,report,reuse)
        results.append(f'{name} root SHA-256 {digest(root)}')
        efi=package(lab,work,name,root,virtio_disk=True)
        results.append(f'{name} EFI SHA-256 {digest(efi)}')
    for name,cpus in MATRIX.items():
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        results.extend(run_profiles(lab,efi,work,name,cpus,lambda t:check(t,name,report,reuse),
                                    disk=disk,seconds=180))
        need(f'{name} disk SHA-256 {DISK_SHA}' in results,'Unexpected disk')
    (work/'summary.log').write_text('\n'.join(results)+'\n')


def options(argv):
    need(argv[2:] in ([],['--reuse'],['--libkernel']),'Expected lab path and optional --reuse or --libkernel')
    lab=Path(argv[1]).resolve()
    apple='--libkernel' in argv
    mode='apple-init' if apple else 'reuse' if '--reuse' in argv else 'layout'
    return lab,lab/'storage-lab/pac-kernel'/mode,mode!='layout',apple


if __name__=='__main__':
    os.umask(0o077)
    run(*options(sys.argv))
