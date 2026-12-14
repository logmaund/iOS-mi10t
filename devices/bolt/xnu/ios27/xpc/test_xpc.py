"""Paired XNU test for typed dictionaries, discovery and lazy service startup."""
from pathlib import Path
import os, re, sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'mach'))
from test_mach import stage as stage_mach
from test_services import check_boot, expected, need, run

RESULT='2 services, 3 launches, 6 jobs, manager exit 0'


def stage(lab,work):
    return stage_mach(lab,work,sources=here,manager='manager',xpc=True)


def check(text,name):
    text=text.replace('\r','')
    check_boot(text,name)
    app=[line for line in expected('base') if line.startswith('DYN ')]
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','IPC ','DYN ','fork: '))]
    want=['ARCH manager','IPC dictionary matches reference bytes and rejects invalid fields',
          'IPC discovered two idle services',
          'IPC unknown name and wrong type caused zero launches',*app,
          'IPC cold, direct and warm calls shared one Objective-C process',
          'IPC scale stayed live while probe retired',*app,
          'IPC fresh probe returned 75 with full tag and binary data',
          'IPC manager reaped three on-demand workers',
          'fork: child ran it and exited with 0','ARCH finished']
    need(rows==want,(name,rows))
    return RESULT


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/xpc',stage,check)
