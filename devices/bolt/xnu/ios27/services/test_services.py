"""Run the project service and its supervisor in paired XNU guests."""
import os, re, shutil, sys
from pathlib import Path

here=Path(__file__).resolve().parent
sys.path[:0]=[str(here.parent/d) for d in ('arm64-objc','arm64e','pac-kernel')]
from test_classes import expected
from fixtures import build, need
from run import build_root
from build import digest
from experiment import package
from phone_pair import run_profiles

MATRIX={'baseline':('profile-core','max'),'experimental':('cortex-a710','max')}
RESULT='5 exits, 2 replies, supervisor exit 0'


def stage(lab,work):
    out=work/'build'
    build(lab,out,service=True)
    def programs(bindir,call):
        call(lab/'bin/clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
             '-fno-stack-protector','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',
             '-c',here/'supervisor.c','-o','supervisor.o')
        call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
             '-e','_start','supervisor.o','-o',bindir/'supervisor')
        (bindir/'supervisor').chmod(0o700)
        shutil.copy2(out/'classes',bindir/'worker')
    return build_root(lab,work,['supervisor'],programs,helpers=['worker'],
                      libraries={'dyld':out/'dyld','libClasses.dylib':out/'base.dylib'})


def transcript():
    app=[line for line in expected('base') if line.startswith('DYN ')]
    started=app[:app.index('DYN main entered')+1]
    temporary=started+['DYN temporary failure requested']
    retry=['JOB exit 75 confirmed, retrying once']
    return (['ARCH supervisor','JOB start']+temporary+retry+app+['DYN two jobs complete',
            'JOB one new process returned 12 and 40']+started+['DYN request rejected',
            'JOB exit 64 confirmed, no retry']+temporary+retry+temporary+['JOB retry limit reached',
            'JOB five child exit events matched wait4','fork: child ran it and exited with 0','ARCH finished'])


def check_boot(text,name):
    text=text.replace('\r','')
    need('Darwin Kernel Version 12377.121.6:' in text and text.count('a shell on the console')==1
         and text.index('a shell on the console')>text.find('ARCH finished'),'Missing XNU or shell')
    for term in ('panic(','a64emu:','ROUNDTRIP-FAIL','pac: WARNING','Synchronous Exception',
                 'XNU returned','EXC_CORPSE_NOTIFY','hakios: crash ', 'ends by signal '):
        need(term not in text,'Unexpected '+term)
    if name=='baseline':
        need('no __DATA,__pac_keys section' in text and 'pointers signed' not in text,'Archived kernel')
    else:
        need(text.count('pac: ROUNDTRIP-OK')==1 and 'pac: key check mismatches 0' in text and
             re.search(r'pac: keys made, [1-9a-f][0-9a-f]* pointers signed, [0-9a-f]+ rebased, 0 skipped',text),
             'Experimental kernel')


def check(text,name):
    text=text.replace('\r','')
    check_boot(text,name)
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','JOB ','DYN ','fork: '))]
    need(rows==transcript(),(name,rows))
    return RESULT


def run(lab,work,stage=stage,check=check):
    root=stage(lab,work)
    tree=work.parent/'xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Experimental kernel tree')
    results=['root SHA-256 '+digest(root)]
    for name,cpus in MATRIX.items():
        efi=package(lab,work,name,root)
        results.append(f'{name} EFI SHA-256 {digest(efi)}')
        results.extend(run_profiles(lab,efi,work,name,cpus,lambda text: check(text,name)))
    (work/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    work=lab/'storage-lab/pac-kernel/services'
    run(lab,work)
