"""Require complete, internally consistent logs for every QEMU run."""
from pathlib import Path
import sys
from build import digest, need, kernel
from experiment import CPUS, check
from phone_pair import reports


def controls(lab):
    work=lab/'storage-lab/pac-kernel'
    original=lab/'known-good/usb-log-test10/payload/bolt.macho'
    need(digest(work/'baseline/bolt.macho')==digest(original),'Wrong baseline')
    need(digest(work/'arm64e/bolt.macho')==digest(work/'matrix/bolt.macho')==
         digest(work/'xnu'/kernel),'Experimental kernels differ')
    need(digest(work/'baseline/root.img')==digest(work/'arm64e/root.img')==
         digest(lab/'storage-lab/authlink/vm/root.img'),'Comparison roots differ')
    total=0
    for mode in ('baseline','arm64e','matrix'):
        summary=(work/('matrix.log' if mode=='matrix' else 'summary.log')).read_text().splitlines()
        efi=work/mode/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        need(f'{mode} EFI {digest(efi)}' in summary,'Base EFI hash')
        for phone,cpu,path,log,result in reports(efi,work,mode,CPUS,summary):
            need(check(log,mode)==result,'Wrong paired result')
            changes=[('a shell on the console',''),('ARCH finished',''),('ARCH finished','panic(cpu 0)\nARCH finished'),
                     ('AUTH IA ','AUTH DA '),('AUTH DA ','AUTH IA '),('ran it and exited','stopped'),
                     ('ARCH finished','a64emu: unexpected\nARCH finished')]
            if mode=='baseline':
                changes.extend([('exited with 74','exited with 57'),('no __DATA,__pac_keys section','')])
            else:
                changes.extend([('exited with 57','exited with 74'),('ROUNDTRIP-OK','ROUNDTRIP-FAIL'),
                                ('mismatches 0','mismatches 1'),(' 0 skipped',' 1 skipped')])
            if mode=='matrix':
                changes.extend([('exited with 61','exited with 57'),('205 profiles passed','incomplete')])
            for old,new in changes:
                need(old in log,old)
                try:
                    check(log.replace(old,new,1),mode)
                except ValueError:
                    total+=1
                else:
                    raise AssertionError((mode,cpu,old))
    print('PASS 12 paired logs and staged files verified,',total,'altered logs rejected')


if __name__=='__main__':
    controls(Path(sys.argv[1]).resolve())
