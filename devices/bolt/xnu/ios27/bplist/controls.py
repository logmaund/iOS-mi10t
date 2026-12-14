"""Validate the binary policy runs and the guest-to-Mac state handoff."""
from pathlib import Path
from tempfile import TemporaryDirectory
import plistlib, re, subprocess, sys
from test_binary import (MATRIX, PHASES, RESULT, binary, check, commit, digest, jobs,
                         need, state, targets, validate_override)
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'plist'))
from verify_volumes import verify_volumes


def changes(phase,text):
    elapsed=re.search(r'^IPC elapsed_us (\d{8})$',text,re.M)[1]
    return (
        ('virtio_blk=1','virtio_blk=0'),
        ('virtio-blk: /dev/rvblk0','missing'),
        ('IPC binary jobs validated, invalid inputs rejected',''),
        ('IPC READ 62','IPC READ 61'),
        ('IPC initial registration',''),
        ('IPC elapsed_us '+elapsed,'IPC elapsed_us 00000001'),
        ('IPC abnormal exit restarted after throttle','IPC restarted immediately'),
        ('IPC SAVE 62','IPC SAVE 61') if phase=='save' else ('verified 18','verified 12'),
        ('IPC clean exit left service stopped','IPC restarted after clean exit'),
        ('exited with 0','exited with 33'),
        ('a shell on the console',''),
        ('ARCH finished','panic(guest)\nARCH finished'))


def verify(lab):
    work=lab/'storage-lab/pac-kernel/bplist'
    path=work/'disabled.plist'
    saved=path.read_bytes()
    validate_override(saved)
    rows=(work/'summary.log').read_text().splitlines()
    need(rows.count('override SHA-256 '+digest(path))==1,'Saved file mismatch')
    volumes={}
    for phase in PHASES:
        data=binary({}) if phase=='save' else saved
        volumes[phase]=(work/(phase+'.apfs'),[*jobs().values(),data])

    def validate(text,name,phase):
        result=check(text,name,phase)
        need(state(text,'SAVE' if phase=='save' else 'READ')==saved,'Override changed across boots')
        return result

    verify_volumes(lab,work,volumes,validate,RESULT,changes)
    # An incomplete or inconsistent set of saves must preserve the prior file.
    with TemporaryDirectory(dir=work) as td:
        folder=Path(td)
        for file,raw in {**jobs(),'disabled.plist':saved}.items():
            target=folder/file
            target.write_bytes(raw)
            xml=subprocess.check_output(['/usr/bin/plutil','-convert','xml1','-o','-',target])
            need(plistlib.loads(xml)==plistlib.loads(raw),'macOS decoded different settings')
        print('PASS macOS read both binary job files and the guest-written override')
        good=[saved]*sum(len(targets(cpus)) for cpus in MATRIX.values())
        previous=commit(folder,good)
        for bad in (good[:-1],good[:-1]+[binary({})],[binary({})]*len(good)):
            try:
                commit(folder,bad)
            except ValueError:
                need(previous.read_bytes()==saved,'Previous override lost')
            else:
                raise AssertionError('Invalid relay commit accepted')
    print('PASS byte-identical override across cold boots, 3 failed saves preserved prior state')


if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve())
