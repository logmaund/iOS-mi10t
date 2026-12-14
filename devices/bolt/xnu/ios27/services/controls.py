"""Offline checks for the paired supervisor logs and exact embedded artifacts."""
import sys
from pathlib import Path
from test_services import MATRIX, RESULT, check
from build import digest, kernel, need
from fixtures import inspect_client
from phone_pair import reports, targets


def verify(lab):
    work=lab/'storage-lab/pac-kernel/services'
    rows=(work/'summary.log').read_text().splitlines()
    root=work/'vm/root.img'
    need(rows.count('root SHA-256 '+digest(root))==1,'Changed service RAM disk')
    image=root.read_bytes()
    out=work/'build'
    inspect_client(out/'classes',lab/'bin',service=True)
    for artifact in (work/'vm/fixtures/bin/supervisor',out/'classes',out/'base.dylib',out/'dyld'):
        need(image.count(artifact.read_bytes())==1,'Wrong service payload '+artifact.name)
    count=rejected=0
    for name,cpus in MATRIX.items():
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        source=lab/'known-good/usb-log-test11/payload/bolt.macho' if name=='baseline' else work.parent/'xnu'/kernel
        payload=(efi.parents[3]/'ram.bin').read_bytes()
        need(rows.count(f'{name} EFI SHA-256 {digest(efi)}')==1 and
             payload.count(image)==payload.count(source.read_bytes())==1,'Wrong kernel or RAM disk')
        for phone,cpu,path,text,outcome in reports(efi,work,name,cpus,rows):
            need(check(text,name)==outcome==RESULT,'Service outcome')
            count+=1
            for original,replacement in (
                ('JOB one new process returned 12 and 40','JOB one new process returned 12 and 41'),
                ('JOB exit 75 confirmed, retrying once',''),
                ('DYN request rejected','DYN two jobs complete'),
                ('JOB retry limit reached','JOB exit 75 confirmed, retrying once'),
                ('JOB five child exit events matched wait4',''),
                ('ran it and exited with 0','ran it and exited with 103'),
                ('a shell on the console',''),
                ('ARCH finished','panic(guest)\nARCH finished')):
                try:
                    check(text.replace(original,replacement,1),name)
                except ValueError:
                    rejected+=1
                else:
                    raise AssertionError((path,original))
    need(count==sum(len(targets(cpus)) for cpus in MATRIX.values())==
         sum(row.startswith('PASS ') for row in rows),'Incomplete service runs')
    print(f'PASS {count} service boots, {rejected} altered transcripts rejected')


if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve())
