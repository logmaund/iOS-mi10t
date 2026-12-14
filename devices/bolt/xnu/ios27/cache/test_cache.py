"""Exercise the actual cache APFS volume on both QEMU profiles."""
import os, re, sys, json
from pathlib import Path
from inventory import here, inventory, launch_header, need, DISK_SHA
sys.path.insert(0,str(here.parent/'services'))
from test_services import MATRIX,build_root,check_boot,digest,package,run_profiles

RESULT='103 mappings, 4684 headers, SpringBoard export, 1856 reachable'


def check(text,name,rows):
    text=text.replace('\r','')
    check_boot(text,name)
    need('virtio_blk=1' in text and 'virtio-blk: /dev/rvblk0 in slot ' in text and
         text.count('apfs: volume 0 "Rave24A446.D52gSystemCryptex"')==1,'Expected cache APFS volume')
    actual=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line)
            for line in text.splitlines() if line.startswith(('ARCH ','DSC ','fork: '))]
    need(actual==['ARCH cache',*rows,'fork: child ran it and exited with 0','ARCH finished'],
         ('Cache guest output',actual))
    return RESULT


def stage(lab,work,report):
    (work/'launch.h').write_text(launch_header(report))
    def programs(bindir,call):
        call(lab/'bin/clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
             '-fno-stack-protector','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',
             '-I',work,'-c',here/'cache.c','-o','cache.o')
        call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
             '-e','_start','cache.o','-o',bindir/'cache')
        (bindir/'cache').chmod(0o700)
    return build_root(lab,work,['cache'],programs)


def run(lab,work):
    disk,report=inventory(lab,work)
    print('Mac reference ready for',report['headers'],'images and',len(report['dependencies']),'reachable libraries',flush=True)
    (work/'reference.json').write_text(json.dumps(report,indent=2)+'\n')
    root=stage(lab,work,report)
    tree=work.parent/'xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Experimental kernel tree')
    results=['root SHA-256 '+digest(root)]
    for name,cpus in MATRIX.items():
        efi=package(lab,work,name,root,virtio_disk=True)
        results.append(f'{name} EFI SHA-256 {digest(efi)}')
        results.extend(run_profiles(lab,efi,work,name,cpus,
                       lambda text:check(text,name,report['rows']),disk=disk,seconds=180))
        need(f'{name} disk SHA-256 {DISK_SHA}' in results,'Wrong disk digest')
    (work/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/cache')
