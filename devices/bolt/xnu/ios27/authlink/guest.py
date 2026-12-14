"""Check the same address-dependent compiler assignments under archived XNU."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'arm64e'))
from run import need, package_guest


def check(text,cpu):
    text=text.replace('\r','')
    rows=[re.sub(r'^fork: child \d+ ', 'fork: child ', line) for line in text.splitlines()
          if line.startswith(('ARCH ','AUTH ','fork: '))]
    need('panic(' not in text and 'a shell on the console' in text,'Incomplete guest run')
    need(rows==['ARCH table','AUTH IA identical','AUTH DA identical',
                'AUTH stopped before binding','fork: child ran it and exited with 74','ARCH finished'],rows)
    if cpu=='cortex-a55':
        need('a64emu:' in text and 'PAC/AUT' in text,'Check emulation')
    return f'{cpu} stopped before binding (74), IA and DA identical across locations'


def run(lab):
    work=lab/'storage-lab/authlink'
    tools=lab/'bin'
    hak=lab/'hakios'
    def compile_programs(bindir,call):
        objects=[]
        for name in ('table','leaf'):
            obj=work/(name+'.o')
            call(tools/'clang','-target','arm64e-apple-ios16.5','-ffreestanding','-fno-builtin',
                 '-DGUEST','-DBOLT_BIAS=2','-I',hak/'tools/qemu-init','-fno-stack-protector',
                 '-O2','-Wall','-Wextra','-Werror','-c',here/(name+'.c'),'-o',obj)
            objects.append(obj)
        program=bindir/'table'
        call('/usr/bin/ld','-static','-arch','arm64e','-platform_version','ios','16.5','16.5',
             '-e','_start',*objects,'-o',program)
        program.chmod(0o700)
        listing=subprocess.check_output([tools/'llvm-objdump','-d',program],text=True)
        (work/'table.listing').write_text(listing)
        for name in ('pacia','pacda','autda','blraa'):
            need(re.search(r'\b'+name+r'\b',listing),name)
    efi=package_guest(lab,work,['table'],compile_programs)
    digest=hashlib.sha256(efi.read_bytes()).hexdigest()
    results=['EFI SHA-256 '+digest]
    for cpu in ('max','cortex-a55'):
        log=work/(cpu+'.log')
        log.unlink(missing_ok=True)
        need(hashlib.sha256(efi.read_bytes()).hexdigest()==digest,'EFI changed')
        subprocess.run(['bash',hak/'tools/bolt-test.sh','--until','panic\\(|a shell on the console',
                        '--seconds','60','--log',log,efi],cwd=lab,check=True,timeout=90,
                       env=dict(os.environ,QEMU_CPU=cpu,QEMU_MEMORY='3072M'))
        results.append(check(log.read_text(errors='replace'),cpu))
        print(results[-1],flush=True)
    (work/'guest.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve())
