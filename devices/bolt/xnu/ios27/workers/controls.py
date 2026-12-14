"""Independently recheck guest logs, ARM64 programs and removable-media payload."""
from pathlib import Path
from tempfile import TemporaryDirectory
import lzma, sys
from test_workers import check, digest, inspect, kernel, MATRIX, need, PROGRAMS
from phone_pair import reports as paired_reports


def controls(lab):
    work=lab/'storage-lab/pac-kernel/workers'
    summary=(work/'summary.log').read_text().splitlines()
    root=(work/'vm/root.img').read_bytes()
    need('root SHA-256 '+digest(work/'vm/root.img') in summary,'RAM disk hash')
    binaries={}
    for program in PROGRAMS:
        path=work/'vm/fixtures/bin'/program
        data=binaries[program]=path.read_bytes()
        need(root.count(data)==1 and f'{program} SHA-256 {digest(path)}' in summary,program)
        offset=inspect(lab/'bin',path)
        with TemporaryDirectory(dir=work) as temp:
            sample=Path(temp)/'fixture'
            for index in (0,8,16,24,32,40,48,56,71):
                copy=bytearray(data)
                copy[offset+index]^=1
                sample.write_bytes(copy)
                try:
                    inspect(lab/'bin',sample)
                except ValueError as error:
                    if str(error) not in ('Two TLV descriptors','TLS template'): raise
                else:
                    raise AssertionError(('Accepted damaged descriptor or template',program,index))
    need(binaries['workers']!=binaries['short'],'Expected one independent negative test')

    original=lab/'known-good/usb-log-test10/payload/bolt.macho'
    reports=[]
    for name,cpus in MATRIX.items():
        source=original if name=='baseline' else work.parent/'xnu'/kernel
        efi=work/name/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        need(f'{name} kernel SHA-256 {digest(source)}' in summary and
             f'{name} EFI SHA-256 {digest(efi)}' in summary,'Matrix image hash')
        data=efi.read_bytes()
        need(data.count(root)==1 and data.count(source.read_bytes())==1,'Embedded kernel and root')
        for phone,cpu,path,text,result in paired_reports(efi,work,name,cpus,summary):
            need(result=='workers exit 0 short exit 119','Missing result')
            reports.append((name,path,PROGRAMS))

    vm=work/'media/vm'
    packed=(vm/'standalone/ram.lzma').read_bytes()
    raw=lzma.decompress(packed)
    release=(vm/'root.img').read_bytes()
    need(raw.count(original.read_bytes())==1 and raw.count(release)==1 and
         release.count(binaries['workers'])==1 and binaries['short'] not in release,'Media contents')
    for model in ('bolt','qemu'):
        path=vm/'packed'/model/'EFI/BOOT/BOOTAA64.EFI'
        data=path.read_bytes()
        need(data.count(packed)==1 and (b'Razer display or timer mismatch' in data)==(model=='bolt')
             and f'PASS packed {model} SHA-256 {digest(path)}' in summary,'Board-specific image')
    refusal=(work/'media-bolt.log').read_text(errors='replace')
    need('STOP: Razer display or timer mismatch' in refusal and 'Starting XNU' not in refusal
         and 'Darwin Kernel Version' not in refusal,'Unexpected firmware result')
    reports.append(('baseline',work/'media-qemu.log',['workers']))
    rejected=0
    for name,path,programs in reports:
        text=path.read_text(errors='replace').replace('\r','')
        check(text,name,programs)
        changes=[('128 jobs','127 jobs'),('four thread lifetimes','five thread lifetimes'),
                 ('four lazy TLS allocations','three lazy TLS allocations'),('four destructors','five destructors'),
                 ('all pages reclaimed','leaked a page'),('foreign unlock rejected','foreign unlock allowed'),
                 ('1024 synchronized','1023 synchronized'),('exited with 0','exited with 1'),
                 ('ARCH finished','panic(cpu 0)\nARCH finished'),('a shell on the console','')]
        if 'short' in programs:
            changes.extend([('rejected short count 1023','rejected short count 1022'),
                            ('exited with 119','exited with 0')])
        changes.extend((row,'') for row in text.splitlines() if row.startswith(('ARCH ','WORK ','fork: ')))
        for old,new in changes:
            need(old in text,old)
            try:
                check(text.replace(old,new,1),name,programs)
            except ValueError:
                rejected+=1
            else:
                raise AssertionError((path,old))
    print('PASS',len(reports),'guest reports, board refusal, 18 TLS changes and',rejected,'bad reports rejected')


if __name__=='__main__':
    controls(Path(sys.argv[1]).resolve())
