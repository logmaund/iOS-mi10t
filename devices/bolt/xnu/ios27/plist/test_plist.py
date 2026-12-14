"""Boot one unchanged userland with two persistent APFS policy volumes."""
import os, plistlib, re, subprocess, sys
from pathlib import Path
from tempfile import TemporaryDirectory

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'mach'))
from test_mach import stage as stage_mach
from test_services import MATRIX, check_boot, digest, expected, need, package
from phone_pair import run_profiles

VARIANTS=('primary','alternate')
FILES=('probe.plist','scale.plist','idle.plist')
RESULT='3 plists, 2 replies, 1 disabled, exit 0'


def config(variant):
    data=[]
    for file in FILES:
        raw=(here/'jobs'/variant/file).read_bytes()
        job=plistlib.loads(raw)
        label='org.darwin.'+file[:-6]
        need(job['Label']==label and job['MachServices']=={label:True} and
             job['ProgramArguments']==['/bin/worker' if file=='probe.plist' else '/bin/scale'] and
             all(type(job[k]) is bool for k in ('Disabled','KeepAlive','RunAtLoad')),file)
        data.append(raw)
    return data


def fingerprint(data):
    value=2166136261
    for b in b''.join(data):
        value=((value^b)*16777619)&0xffffffff
    return f'{value:08x}'


def volume(lab,work,variant):
    data=config(variant)
    disk=work/f'{variant}-{fingerprint(data)}.apfs'
    if not disk.exists():
        with TemporaryDirectory(dir=work) as tmp:
            folder=Path(tmp)/'jobs'
            folder.mkdir()
            for file,raw in zip(FILES,data):
                (folder/file).write_bytes(raw)
            image=Path(tmp)/'volume.apfs'
            subprocess.run([sys.executable,'-B',lab/'hakios/tools/apfs/mkapfs.py',
                            '-o',image,'Policy='+str(folder)],check=True)
            image.chmod(0o400)
            image.rename(disk)
    need(disk.is_file() and not disk.is_symlink() and disk.stat().st_size==4*1024**2,
         'Expected a private 4 MiB policy volume')
    raw=disk.read_bytes()
    need(all(raw.count(file)==1 for file in data),'Configuration image mismatch')
    return disk


def check(text,name,variant):
    text=text.replace('\r','')
    check_boot(text,name)
    need('virtio_blk=1' in text and 'virtio-blk: /dev/rvblk0 in slot ' in text,'Missing virtio disk')
    app=[line for line in expected('base') if line.startswith('DYN ')]
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','IPC ','DYN ','fork: '))]
    blocked='IPC Disabled blocked startup and lookup'
    demand='IPC lookup started idle service'
    if variant=='primary':
        policy=[*app,'IPC startup probe',*app,'IPC KeepAlive restored service before lookup',
                blocked,'IPC lookup reused active service',demand]
    else:
        policy=['IPC startup scale','IPC RunAtLoad left service idle after exit',
                blocked,*app,demand,demand]
    want=['ARCH manager','IPC plist defaults and rejection checks passed',
          'IPC APFS catalog '+fingerprint(config(variant)),*policy,
          'IPC client verified 12 and 18, services stopped',
          'fork: child ran it and exited with 0','ARCH finished']
    need(rows==want,(name,variant,rows))
    return RESULT


def run(lab,work):
    root=stage_mach(lab,work,sources=here,manager='manager',xpc=True)
    tree=work.parent/'xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Experimental kernel tree')
    results=['root SHA-256 '+digest(root)]
    disks={v:volume(lab,work,v) for v in VARIANTS}
    for name,cpus in MATRIX.items():
        efi=package(lab,work,name,root,virtio_disk=True)
        results.append(f'{name} EFI SHA-256 {digest(efi)}')
        for v,disk in disks.items():
            rows=run_profiles(lab,efi,work,name+'-'+v,cpus,
                              lambda text:check(text,name,v),disk=disk)
            results.extend(rows)
    (work/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/plist')
