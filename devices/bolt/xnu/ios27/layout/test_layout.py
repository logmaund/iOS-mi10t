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


def reference(lab,work):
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
    return disk,report


def header(report):
    layout=report['layout']
    # The interpreter must start before any relocations are available.
    # Use inline character arrays instead of a table of absolute pointers.
    return (f'#define LAYOUT_LOW {layout["low"]}ULL\n#define LAYOUT_SPAN {layout["span"]}ULL\n'
            f'#define LAYOUT_GAPS {len(layout["gaps"])}u\n#define TRIE_DIGEST {report["trie_digest"]}ULL\n'
            'static const char roots[][128]={'+','.join(map(json.dumps,report['roots']))+'};\n'
            'static const char entry_name[]='+json.dumps(report['entry'])+';\n')


def payload(name):
    if name=='baseline':
        return 'classes',{'libClasses.dylib':'base.dylib'},57
    files,code,_=scenarios()['base']
    return 'app',files,code


def stage(lab,work,name,report):
    out=work/'build'
    out.mkdir(exist_ok=True,parents=True)
    (out/'launch.h').write_text(header(report))
    if name=='baseline': arm64(lab,out,layout=True)
    else: arm64e(lab,out,initializers=True,layout=True)
    program,files,_=payload(name)
    def programs(bindir,call):
        shutil.copy2(out/program,bindir/'linked')
        (bindir/'linked').chmod(0o700)
    libs={k:out/v for k,v in files.items()}
    return build_root(lab,work,['linked'],programs,libraries={'dyld':out/'dyld',**libs})


def transcript(name,report):
    _,_,code=payload(name)
    if name=='baseline':
        dyn=[s for s in expected('base') if s.startswith('DYN ')]
        pos=dyn.index('DYN main entered')
    else:
        dyn=['DYN format 12 verified',*scenarios()['base'][2]]
        pos=len(dyn)
    layout=report['layout']
    edges='cached 0 project 1' if name=='baseline' else 'cached 4 project 4'
    return ['ARCH linked',*report['rows'][:-2],
            f'LAYOUT one span {layout["span"]} gaps {len(layout["gaps"])} guards 2',
            *dyn[:pos],'LAYOUT dependency edges '+edges,'LAYOUT child inherited and released, parent intact',*dyn[pos:],
            f'LAYOUT parent released after result {code}',
            f'fork: child ran it and exited with {code}','ARCH finished']


def check(text,name,report):
    text=text.replace('\r','')
    check_boot(text,name)
    need('virtio_blk=1' in text and 'virtio-blk: /dev/rvblk0 in slot ' in text and
         text.count('apfs: volume 0 "Rave24A446.D52gSystemCryptex"')==1,'Cache disk')
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',s) for s in text.splitlines()
          if s.startswith(('ARCH ','DSC ','LAYOUT ','DYN ','fork: '))]
    need(rows==transcript(name,report),(name,rows))
    return 'single cache span, inherited view, '+('ARM64 classes' if name=='baseline' else 'ARM64e constructors')


def run(lab,work):
    disk,report=reference(lab,work)
    (work/'reference.json').write_text(json.dumps(report,indent=2)+'\n')
    tree=work.parent/'xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Experimental kernel tree')
    results=[]
    for name in MATRIX:
        root=stage(lab,work/name,name,report)
        results.append(f'{name} root SHA-256 {digest(root)}')
        efi=package(lab,work,name,root,virtio_disk=True)
        results.append(f'{name} EFI SHA-256 {digest(efi)}')
    for name,cpus in MATRIX.items():
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        results.extend(run_profiles(lab,efi,work,name,cpus,lambda t:check(t,name,report),
                                    disk=disk,seconds=180))
        need(f'{name} disk SHA-256 {DISK_SHA}' in results,'Unexpected disk')
    (work/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/layout')
