"""Boot a private Mach directory, a dynamic ObjC service and a separate client."""
from pathlib import Path
import os, re, shutil, sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'services'))
from test_services import build_root, check_boot, expected, need, run
from fixtures import build

RESULT='3 registrations, 6 replies, 3 removals, registry exit 0'


def stage(lab,work,*,sources=here,manager='registry',xpc=False):
    out=work/'build'
    build(lab,out,mach=not xpc,xpc=xpc)
    def programs(bindir,call):
        for binary in (manager,'client','scale'):
            obj=binary+'.o'
            call(lab/'bin/clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
                 '-fno-stack-protector','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',
                 '-c',sources/(binary+'.c'),'-o',obj)
            call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
                 '-e','_start',obj,'-o',bindir/binary)
            (bindir/binary).chmod(0o700)
        shutil.copy2(out/'classes',bindir/'worker')
    return build_root(lab,work,[manager],programs,helpers=['worker','client','scale'],
                      libraries={'dyld':out/'dyld','libClasses.dylib':out/'base.dylib'})


def check(text,name):
    text=text.replace('\r','')
    check_boot(text,name)
    app=[line for line in expected('base') if line.startswith('DYN ')]
    cycle=app+['IPC registered org.darwin.probe, duplicate declined',
               'IPC near miss rejected, two send rights delivered',
               'IPC direct replies 12, 24 and 40 verified',
               'IPC lookup after exit returned missing']
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','IPC ','DYN ','fork: '))]
    need(rows==['ARCH registry','IPC private bootstrap installed',
                'IPC registered org.darwin.scale']+cycle*2+
         ['IPC both names retired after two generations','fork: child ran it and exited with 0','ARCH finished'],(name,rows))
    return RESULT


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/mach',stage,check)
