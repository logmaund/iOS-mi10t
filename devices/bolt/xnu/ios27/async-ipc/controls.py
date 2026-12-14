"""Verify paired asynchronous IPC images, logs and altered transcripts."""
from pathlib import Path
import sys
from test_async import RESULT, check
from verify_service import verify

CHANGES=(
    ('IPC cycle and missing dependency rejected before launch',''),
    ('IPC two clients and four outstanding jobs','IPC one client and two outstanding jobs'),
    ('IPC scale ready',''),
    ('DYN Child +load',''),
    ('IPC Objective-C worker ready','IPC Objective-C worker ready\nIPC Objective-C worker ready'),
    ('IPC scale terminated, pending replies abandoned',''),
    ('one result retained, three jobs recovered','four jobs replayed'),
    ('matched replies in order 2 then 1','matched replies in order 1 then 2'),
    ('confirmed call counts 4 and 3','confirmed call counts 4 and 4'),
    ('four typed errors, zero dependent calls','four typed errors, one dependent call'),
    ('IPC clean batch after failure confirmed call counts 4 and 4',''),
)

if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve(),'async-ipc',['manager','client','scale'],check,RESULT,CHANGES)
