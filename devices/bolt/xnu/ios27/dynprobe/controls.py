"""Recheck the packaged files, matched logs and deliberate report failures."""
from pathlib import Path
import sys
from test import CPUS, cases, check, digest, kernel, need
from profiles import compare


def controls(lab):
    work=lab/'storage-lab/pac-kernel'
    out=work/'dynprobe/full'
    summary=(out/'summary.log').read_text().splitlines()
    profiles=compare(out/'app')
    need(len(profiles)==212 and len(set(profiles[7:]))==205,'Profile count')
    need(sum(p[0]=='bind' for p in profiles)==10,'Bind count')
    providers=[name for name,_ in cases.values() if name]
    for name in ['app','dyld',*providers]:
        need(f'{name} SHA-256 {digest(out/name)}' in summary,'Fixture changed')
    rejected=0
    for label,(lib,status) in cases.items():
        package=work/('dyn212-'+label)
        efi=package/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        need(f'{label} EFI SHA-256 {digest(efi)}' in summary,'Packaging changed')
        need(digest(package/'bolt.macho')==digest(work/'xnu'/kernel),'Different kernel')
        root=(package/'root.img').read_bytes()
        need(efi.read_bytes().count(root)==1,'Different embedded RAM disk')
        for name in ['app','dyld',*providers]:
            copies=int(name in ('app','dyld',lib))
            need(root.count((out/name).read_bytes())==copies,'Unexpected file on '+label+': '+name)
        for cpu in CPUS:
            text=(out/(label+'-'+cpu+'.log')).read_text(errors='replace')
            need(check(text,label)==status and f'PASS {label} {cpu} exit {status}' in summary,label)
            changes=[('ARCH finished',''),('a shell on the console',''),('DYN format 12 verified',''),
                     ('ARCH probe','panic(cpu 0)\nARCH probe'),('ARCH probe','a64emu: unexpected\nARCH probe'),
                     ('ROUNDTRIP-OK','ROUNDTRIP-FAIL'),('mismatches 0','mismatches 1'),
                     (' 0 skipped',' 1 skipped'),(f'exited with {status}','exited with 92')]
            if label in ('base','changed'):
                changes.extend([('DYN resolved','DYN unexpected'),('DYN 10 binds','DYN 9 binds')])
            else:
                changes.append(('ARCH finished','DYN 10 binds 202 rebases read-only\nARCH finished'))
            for old,new in changes:
                need(old in text,'Unexpected control source')
                try:
                    check(text.replace(old,new,1),label)
                except ValueError:
                    rejected+=1
                else:
                    raise AssertionError((label,cpu,old))
    print('PASS 4 packages, 8 original reports,',rejected,'altered reports rejected')


if __name__=='__main__':
    controls(Path(sys.argv[1]).resolve())
