"""Offline verification of disk identity, guest policy and paired boot results."""
from pathlib import Path
import sys
from test_plist import MATRIX, RESULT, VARIANTS, check, config, digest, fingerprint, need
from build import kernel
from fixtures import inspect_client
from phone_pair import PHONES, reports, targets


def verify(lab):
    work=lab/'storage-lab/pac-kernel/plist'
    rows=(work/'summary.log').read_text().splitlines()
    root=work/'vm/root.img'
    need(rows.count('root SHA-256 '+digest(root))==1,'RAM root digest')
    image=root.read_bytes()
    out=work/'build'
    inspect_client(out/'classes',lab/'bin',mach=True)
    for artifact in (work/'vm/fixtures/bin/manager',work/'vm/fixtures/bin/client',
                     work/'vm/fixtures/bin/scale',out/'classes',out/'base.dylib',out/'dyld'):
        need(image.count(artifact.read_bytes())==1,'Unexpected guest program '+artifact.name)
    disks={}
    for v in VARIANTS:
        data=config(v)
        disk=work/f'{v}-{fingerprint(data)}.apfs'
        need(disk.is_file() and not disk.is_symlink() and disk.stat().st_size==4*1024**2,
             'Missing saved policy disk')
        raw=disk.read_bytes()
        need(all(raw.count(b)==1 and b not in image for b in data),'Expected external configuration')
        disks[v]=digest(disk)
    need(len(set(disks.values()))==len(VARIANTS),'Policy disks must differ')
    count=rejected=0
    for name,cpus in MATRIX.items():
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        source=lab/'known-good/usb-log-test11/payload/bolt.macho' if name=='baseline' else work.parent/'xnu'/kernel
        payload=(efi.parents[3]/'ram.bin').read_bytes()
        need(rows.count(f'{name} EFI SHA-256 {digest(efi)}')==1 and
             payload.count(image)==payload.count(source.read_bytes())==1,'Kernel or RAM disk changed')
        for profile in PHONES:
            hashes={digest(work/'profiles'/f'{name}-{v}'/profile.name/'virtual.efi') for v in VARIANTS}
            need(len(hashes)==1,'Policy swap changed the virtual loader')
        for v in VARIANTS:
            label=f'{name}-{v}'
            need(rows.count(f'{label} disk SHA-256 {disks[v]}')==1,'Disk changed between boots')
            for phone,cpu,path,text,outcome in reports(efi,work,label,cpus,rows):
                need(check(text,name,v)==outcome==RESULT,'Policy outcome')
                count+=1
                other=next(x for x in VARIANTS if x!=v)
                policy='KeepAlive restored' if v=='primary' else 'RunAtLoad left'
                for old,new in (
                    ('virtio_blk=1','virtio_blk=0'),
                    ('virtio-blk: /dev/rvblk0','missing'),
                    ('IPC plist defaults and rejection checks passed',''),
                    (fingerprint(config(v)),fingerprint(config(other))),
                    ('IPC startup ','IPC unexpected startup '),
                    (policy,'wrong policy'),
                    ('Disabled blocked','Disabled allowed'),
                    ('lookup started idle service','lookup reused active service'),
                    ('verified 12 and 18','verified 12 and 17'),
                    ('exited with 0','exited with 33'),
                    ('a shell on the console',''),
                    ('ARCH finished','panic(guest)\nARCH finished')):
                    try:
                        check(text.replace(old,new,1),name,v)
                    except ValueError:
                        rejected+=1
                    else:
                        raise AssertionError((path,old))
    need(count==len(VARIANTS)*sum(len(targets(c)) for c in MATRIX.values())==
         sum(row.startswith('PASS ') for row in rows),'Incomplete policy checks')
    print(f'PASS {count} plist boots, unchanged loaders across disk swaps, {rejected} altered logs rejected')


if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve())
