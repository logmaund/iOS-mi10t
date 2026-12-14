"""QEMU only. Exercise a project class library alongside the archived C programs."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os, re, shutil, sys
from fixtures import BUILDS, build, here, need

sys.path[:0]=[str(here.parent/'arm64e'),str(here.parent/'pac-kernel')]
from run import build_root
from build import digest
from experiment import package, boot

CPUS=('max','cortex-a55')
OLD={'bolt-dynamic':71,'bolt-chain':95,'bolt-indirect':42}
LIBS={'libBolt.dylib':'libBolt2.dylib','libStage.dylib':'libStage7.dylib'}
CODES=dict(base=57,changed=59,held=57,early=150,badload=133,missing=111)

def stage(lab,work,label):
    out=work/'build'
    archive=lab/'known-good/usb-log-test11/payload'
    def programs(bindir,call):
        for name in OLD:
            shutil.copy2(archive/name,bindir/name)
            (bindir/name).chmod(0o700)
        shutil.copy2(out/'classes',bindir/'classes')
    libs={'dyld':out/'dyld',**{dst:archive/src for dst,src in LIBS.items()}}
    if label!='missing': libs['libClasses.dylib']=out/(label+'.dylib')
    root=build_root(lab,work/label,[*OLD,'classes'],programs,libraries=libs)
    efi=package(lab,work/label,'baseline',root)
    image=efi.read_bytes()
    need(image.count((archive/'bolt.macho').read_bytes())==1 and image.count(root.read_bytes())==1,
         'Expected Test 11 kernel and RAM root')
    return efi


def expected(label):
    rows=[]
    for program,status in OLD.items():
        rows.extend(['ARCH '+program,f'fork: child ran it and exited with {status}'])
    rows.append('ARCH classes')
    if label!='missing':
        rows.extend(['DYN three classes registered','DYN NSObject +load','DYN Root +load'])
        if label=='badload':
            rows.append('DYN Child invalid state')
        else:
            rows.extend(['DYN Child +load','DYN main entered','DYN class and metaclass graph verified',
                         'DYN override super and inheritance',
                         'DYN two pools three weak slots',
                         'DYN 13 register helpers passed on parent child and nil',
                         'DYN live instances agree on class self and ancestry',
                         'DYN app superclass and ordinary ownership calls passed',
                         'DYN app changed and restored child ivar'])
            if label=='held': rows.append('DYN strong owner outlives inner pool')
            rows.append('DYN child dealloc')
            if label=='early':
                rows.extend(['DYN root dealloc','DYN early return drained both pools'])
            else:
                rows.extend(['DYN inner weak nil outer and moved live','DYN app nil returns zero',
                             'DYN root dealloc',
                             'DYN all weak slots nil','DYN dealloc and pool ownership balanced',
                             f'DYN app class and instance agree {CODES[label]-52}'])
    return rows+[f'fork: child ran it and exited with {CODES[label]}','ARCH finished']


def check(text,label):
    text=text.replace('\r','')
    need('Darwin Kernel Version 12377.121.6:' in text and 'no __DATA,__pac_keys section' in text and
         text.count('a shell on the console')==1 and text.index('a shell on the console')>text.find('ARCH finished'),
         'Missing ARM64 boot or return to shell')
    for term in ('EXC_CORPSE_NOTIFY','panic(', 'hakios: crash ', 'Synchronous Exception', 'ends by signal ', 'XNU returned', 'a64emu:'):
        need(term not in text,'Unexpected '+term)
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','DYN ','fork: '))]
    need(rows==expected(label),(label,rows))


def run(lab):
    work=lab/'storage-lab/pac-kernel/registers-arm64'
    out=work/'build'
    build(lab,out)
    results=[f'{name} SHA-256 {digest(out/name)}' for name in ['classes','dyld',*[x+'.dylib' for x in BUILDS]]]
    for label in CODES:
        efi=stage(lab,work,label)
        before=digest(efi)
        results.append(f'{label} EFI SHA-256 {before}')
        def exercise(cpu):
            check(boot(lab,efi,cpu,work/f'{label}-{cpu}.log'),label)
            need(digest(efi)==before,'EFI changed')
            return f'PASS {label} {cpu} exit {CODES[label]}'
        with ThreadPoolExecutor(max_workers=2) as pool:
            for line in pool.map(exercise,CPUS):
                print(line,flush=True)
                results.append(line)
    (work/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve())
