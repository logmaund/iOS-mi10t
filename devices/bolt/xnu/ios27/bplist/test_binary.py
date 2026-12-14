"""Carry a guest-written binary override across cold boots of both QEMU profiles."""
import os, plistlib, re, subprocess, sys
from pathlib import Path
from tempfile import TemporaryDirectory, NamedTemporaryFile

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'mach'))
from test_mach import stage as stage_mach
from test_services import MATRIX, check_boot, digest, expected, need, package
from phone_pair import run_profiles, targets

NAMES=('org.darwin.probe','org.darwin.scale')
PHASES=('save','reload')
RESULT='binary policy, gated restart, clean exit'


def binary(value):
    return plistlib.dumps(value,fmt=plistlib.FMT_BINARY)


def jobs():
    common={'RunAtLoad':True,'KeepAlive':{'SuccessfulExit':False}}
    return {'probe.plist':binary(dict(common,Label=NAMES[0],Program='/bin/worker',
               MachServices={NAMES[0]:True},Disabled=False,ThrottleInterval=1)),
            'scale.plist':binary(dict(common,Label=NAMES[1],ProgramArguments=['/bin/scale'],
               MachServices={NAMES[1]:True},Disabled=True,ThrottleInterval=2))}


def state(text,action):
    rows=re.findall(r'^IPC '+action+r' ([0-9a-f]{2,254})$',text,re.M)
    need(len(rows)==1,'Missing or duplicate state record')
    return bytes.fromhex(rows[0])


def validate_override(raw):
    wanted={NAMES[0]:True,NAMES[1]:False}
    need(raw==binary(wanted) and plistlib.loads(raw)==wanted,'Unexpected guest override')


def volume(lab,work,phase,override):
    if phase=='save': need(override==binary({}),'Expected empty initial state')
    else: validate_override(override)
    disk=work/(phase+'.apfs')
    with TemporaryDirectory(dir=work) as td:
        folder=Path(td)/'policy'
        folder.mkdir()
        for file,raw in {**jobs(),'disabled.plist':override}.items():
            (folder/file).write_bytes(raw)
        tmp=Path(td)/'config.apfs'
        subprocess.run([sys.executable,'-B',lab/'hakios/tools/apfs/mkapfs.py',
                        '-o',tmp,'Policy='+str(folder)],check=True)
        tmp.chmod(0o400)
        tmp.replace(disk)
    return disk


def check(text,name,phase):
    text=text.replace('\r','')
    check_boot(text,name)
    need('virtio_blk=1' in text and 'virtio-blk: /dev/rvblk0 in slot ' in text,'Missing policy disk')
    app=[line for line in expected('base') if line.startswith('DYN ')]
    elapsed=re.findall(r'^IPC elapsed_us (\d{8})$',text,re.M)
    period=1000000 if phase=='save' else 2000000
    need(len(elapsed)==1 and period<=int(elapsed[0])<=period+3000000,'Restart interval')
    read=state(text,'READ')
    if phase=='save':
        need(read==binary({}),'Unexpected initial override')
        saved=state(text,'SAVE')
        validate_override(saved)
        ending=['IPC SAVE '+saved.hex(),'IPC client verified 12 and requested scale for next boot']
    else:
        validate_override(read)
        app=[]
        ending=['IPC client verified 18 with saved override']
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','IPC ','DYN ','fork: '))]
    want=['ARCH manager','IPC binary jobs validated, invalid inputs rejected','IPC READ '+read.hex(),
          *app,'IPC initial registration','IPC elapsed_us '+elapsed[0],*app,
          'IPC abnormal exit restarted after throttle',*ending,'IPC clean exit left service stopped',
          'fork: child ran it and exited with 0','ARCH finished']
    need(rows==want,(name,phase,rows))
    return RESULT


def commit(work,records):
    need(len(records)==sum(len(targets(cpus)) for cpus in MATRIX.values()) and
         len(set(records))==1,'All save boots must agree')
    raw=records[0]
    validate_override(raw)
    # Only this test-owned state file can be changed by the relay.
    dst=work/'disabled.plist'
    with NamedTemporaryFile(dir=work,delete=False) as f:
        f.write(raw)
        f.flush()
        os.fsync(f.fileno())
    Path(f.name).replace(dst)
    need(dst.read_bytes()==raw,'Saved state readback')
    return dst


def run(lab,work):
    root=stage_mach(lab,work,sources=here,manager='manager',xpc=True)
    tree=work.parent/'xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Experimental kernel tree')
    results=['root SHA-256 '+digest(root)]
    images={}
    for name in MATRIX:
        images[name]=package(lab,work,name,root,virtio_disk=True)
        results.append(f'{name} EFI SHA-256 {digest(images[name])}')
    records=[]
    for phase in PHASES:
        if phase=='reload':
            path=commit(work,records)
            results.append('override SHA-256 '+digest(path))
            raw=path.read_bytes()
        else:
            raw=binary({})
        disk=volume(lab,work,phase,raw)
        for name,cpus in MATRIX.items():
            label=name+'-'+phase
            results.extend(run_profiles(lab,images[name],work,label,cpus,
                           lambda text:check(text,name,phase),disk=disk))
            for phone,cpu in targets(cpus):
                text=(work/f'{label}-{phone.name}-{cpu}.log').read_text(errors='replace')
                need(state(text,'READ')==raw,'Mounted state differs from saved file')
                if phase=='save': records.append(state(text,'SAVE'))
    (work/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/bplist')
