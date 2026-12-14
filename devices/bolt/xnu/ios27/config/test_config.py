"""Boot identical read-only service configuration tests on Apollo and Bolt."""
from pathlib import Path
import os, re, shutil, subprocess, sys
from reference import reference, here, need
from test_services import build_root, check_boot, expected, run
from fixtures import build

RESULT='729 catalog jobs, 659 standalone jobs, six policy cases, two Mach endpoints'
IPC=['IPC unresolved and disabled job stayed unpublished',
     'IPC two Mach endpoints replied 11 and 12, duplicate and disabled names refused',
     'IPC both names gone after worker exit']


def host(work,rows):
    exe=work/'inspect'
    subprocess.run(['/usr/bin/clang','-std=c11','-O2','-DHOST','-Wall','-Wextra','-Werror',
                    here/'inspect.c','-o',exe],check=True)
    actual=subprocess.check_output([exe,work/'jobs.dat'],text=True).splitlines()
    need(actual==rows,('Mac configuration reader',actual,rows))
    print('PASS Mac reader matches plistlib for both sources and rejects malformed jobs')


def stage(lab,work):
    out=work/'build'
    build(lab,out)
    def programs(bindir,call):
        for name in ('inspect','peer'):
            call(lab/'bin/clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
                 '-fno-stack-protector','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',
                 '-c',here/(name+'.c'),'-o',name+'.o')
            call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
                 '-e','_start',name+'.o','-o',bindir/name)
            (bindir/name).chmod(0o700)
        shutil.copy2(out/'classes',bindir/'classes')
    return build_root(lab,work,['inspect','classes'],programs,helpers=['peer'],
                      libraries={'dyld':out/'dyld','libClasses.dylib':out/'base.dylib',
                                 'jobs.dat':work/'jobs.dat'})


def checker(rows):
    app=expected('base')
    want=['ARCH inspect',*rows,*IPC,'fork: child ran it and exited with 0',*app[app.index('ARCH classes'):]]
    def check(text,name):
        text=text.replace('\r','')
        check_boot(text,name)
        lines=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
               if line.startswith(('ARCH ','CONFIG ','IPC ','DYN ','fork: '))]
        need(lines==want,(name,lines))
        return RESULT
    return check


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    work=lab/'storage-lab/pac-kernel/config'
    work.mkdir(parents=True,exist_ok=True)
    data,rows=reference(lab)
    (work/'jobs.dat').write_bytes(data)
    host(work,rows)
    run(lab,work,stage,checker(rows))
