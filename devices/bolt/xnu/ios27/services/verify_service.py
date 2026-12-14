"""Offline checks for the paired supervisor logs and exact embedded artifacts."""
from test_services import MATRIX
from build import digest, kernel, need
from fixtures import inspect_client
from phone_pair import reports, targets


def verify(lab,suite,binaries,check,result,changes):
    work=lab/'storage-lab/pac-kernel'/suite
    rows=(work/'summary.log').read_text().splitlines()
    root=work/'vm/root.img'
    need(rows.count('root SHA-256 '+digest(root))==1,'Changed service RAM disk')
    image=root.read_bytes()
    out=work/'build'
    inspect_client(out/'classes',lab/'bin',service=suite=='services',mach=suite in ('mach','xpc','async-ipc'))
    executables=[work/'vm/fixtures/bin'/b for b in binaries]
    for artifact in (*executables,out/'classes',out/'base.dylib',out/'dyld'):
        need(image.count(artifact.read_bytes())==1,'Wrong service payload '+artifact.name)
    count=rejected=0
    for name,cpus in MATRIX.items():
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        source=lab/'known-good/usb-log-test11/payload/bolt.macho' if name=='baseline' else work.parent/'xnu'/kernel
        payload=(efi.parents[3]/'ram.bin').read_bytes()
        need(rows.count(f'{name} EFI SHA-256 {digest(efi)}')==1 and
             payload.count(image)==payload.count(source.read_bytes())==1,'Wrong kernel or RAM disk')
        for phone,cpu,path,text,outcome in reports(efi,work,name,cpus,rows):
            need(check(text,name)==outcome==result,'Service outcome')
            count+=1
            for original,replacement in (
                *changes,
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
    print(f'PASS {count} {suite} boots, {rejected} altered transcripts rejected')
