"""Cross-check exact cache volume, EFI payloads and all paired transcripts."""
from pathlib import Path
import json, os, sys
from test_cache import check, inventory, launch_header, MATRIX, digest, RESULT, DISK_SHA, need
from phone_pair import reports, targets
from build import kernel


def verify(lab,work):
    _,report=inventory(lab,work)
    lines=(work/'summary.log').read_text().splitlines()
    need(json.loads((work/'reference.json').read_text())==report and
         (work/'launch.h').read_text()==launch_header(report),'Changed reference inventory')
    root=work/'vm/root.img'
    program=(work/'vm/fixtures/bin/cache').read_bytes()
    image=root.read_bytes()
    need(lines.count('root SHA-256 '+digest(root))==1 and image.count(program)==1 and
         all(k.encode()+b'\0' in program for k in [*report['roots'],report['entry']]),
         'Wrong probe or RAM disk')
    count=rejected=0
    for name,cpus in MATRIX.items():
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        source=lab/'known-good/usb-log-test11/payload/bolt.macho' if name=='baseline' else work.parent/'xnu'/kernel
        payload=(efi.parents[3]/'ram.bin').read_bytes()
        need(lines.count(f'{name} EFI SHA-256 {digest(efi)}')==1 and
             lines.count(f'{name} disk SHA-256 {DISK_SHA}')==1 and
             payload.count(image)==payload.count(source.read_bytes())==1,'Changed kernel, disk or EFI')
        for phone,cpu,path,text,outcome in reports(efi,work,name,cpus,lines):
            need(check(text,name,report['rows'])==outcome==RESULT,'Cache result')
            count+=1
            for bad in [*(text.replace(row,row+' altered',1) for row in report['rows']),
                        text.replace('Rave24A446.D52gSystemCryptex','wrong disk'),
                        text.replace('ran it and exited with 0','ran it and exited with 1'),
                        text.replace('a shell on the console',''),text+'\nDSC end\n',
                        text+'\npanic(guest)\n']:
                try: check(bad,name,report['rows'])
                except ValueError: rejected+=1
                else: raise AssertionError((path,'Expected rejection'))
    need(count==sum(len(targets(c)) for c in MATRIX.values())==sum(l.startswith('PASS ') for l in lines),
         'Incomplete cache runs')
    print(f'PASS {count} cache boots, {rejected} altered transcripts rejected')


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    verify(lab,lab/'storage-lab/pac-kernel/cache')
