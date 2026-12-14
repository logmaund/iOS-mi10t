"""Compare the project's guest paths and policy readers with local 24A446 metadata."""
import json, os, re, shutil, subprocess, sys
from pathlib import Path
from catalog import CACHE, corpus, here, need
from test_services import build_root, check_boot, expected, run
from fixtures import build

RESULT='24A446 comparison, 659 files, 729 indexed jobs, 5 controls'


FIELDS=('XML','binary','oversized','binary opened','binary label','accepted')
METRICS={'standalone':(194,465,82,370,368,0),'index':(0,729,46,638,636,0),
         'controls':(3,2,0,2,2,5)}


def paths(lab):
    report=json.loads((lab/'storage-lab/userspace/audit.json').read_text())
    names=report['closure']
    need(len(set(names))==len(names)==56 and set(report['direct'])<=set(names),'Cache closure')
    return [*names,CACHE,'/System/Library/xpc/launchd.plist']


def stage(lab,work):
    work.mkdir(parents=True,exist_ok=True)
    subprocess.run([sys.executable,'-B',here.parent/'userspace/audit.py',lab],check=True)
    out=work/'build'
    build(lab,out)
    data,_=corpus(lab,work)
    (out/'catalog.dat').write_bytes(data)
    (out/'paths.h').write_text('static const char *const paths[]={\n'+
                               ',\n'.join(map(json.dumps,paths(lab)))+'\n};\n')
    def programs(bindir,call):
        call(lab/'bin/clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
             '-fno-stack-protector','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',
             '-I',out,'-c',here/'probe.c','-o','probe.o')
        call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
             '-e','_start','probe.o','-o',bindir/'audit')
        (bindir/'audit').chmod(0o700)
        shutil.copy2(out/'classes',bindir/'classes')
    return build_root(lab,work,['audit','classes'],programs,
                      libraries={'dyld':out/'dyld','libClasses.dylib':out/'base.dylib',
                                 'catalog.dat':out/'catalog.dat'})


def check(text,name):
    text=text.replace('\r','')
    check_boot(text,name)
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','IPC ','DYN ','fork: '))]
    want=['ARCH audit','IPC ARM64 init interpreter library','IPC missing paths 0058']
    for title,metrics in METRICS.items():
        want.append('IPC '+title)
        want.extend(f'IPC {field} {value:04}' for field,value in zip(FIELDS,metrics,strict=True))
    app=expected('base')
    want+=['fork: child ran it and exited with 0',*app[app.index('ARCH classes'):]]
    need(rows==want,(name,rows))
    return RESULT


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/compat',stage,check)
