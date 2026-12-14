"""Paired async IPC, dependency ordering and partial-batch recovery."""
from pathlib import Path
import os, re, sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'mach'))
from test_mach import stage as stage_mach
from test_services import check_boot, expected, need, run

RESULT='3 batches, 8 results, 4 errors, 2 restarts, exit 0'


def stage(lab,work):
    return stage_mach(lab,work,sources=here,manager='manager',xpc=True)


def check(text,name):
    text=text.replace('\r','')
    check_boot(text,name)
    app=[line for line in expected('base') if line.startswith('DYN ')]
    rows=[re.sub(r'^fork: child [0-9]+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','IPC ','DYN ','fork: '))]
    start=['IPC two clients and four outstanding jobs','IPC scale ready',*app,
           'IPC Objective-C worker ready']
    death='IPC scale terminated, pending replies abandoned'
    restart=[death,'IPC scale ready']
    matched='IPC both clients matched replies in order 2 then 1'
    want=['ARCH manager','IPC cycle and missing dependency rejected before launch',
          *start,*restart,'IPC one result retained, three jobs recovered, dependent PID stable',
          matched,'IPC reverse shutdown confirmed call counts 4 and 3',
          *start,*restart,death,matched,'IPC retry exhausted, four typed errors, zero dependent calls',
          *start,matched,'IPC clean batch after failure confirmed call counts 4 and 4',
          'fork: child ran it and exited with 0','ARCH finished']
    need(rows==want,(name,rows))
    return RESULT


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    run(lab,lab/'storage-lab/pac-kernel/async-ipc',stage,check)
