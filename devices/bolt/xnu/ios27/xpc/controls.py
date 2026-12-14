"""Offline checks for the paired on-demand service test."""
from pathlib import Path
import sys
from test_xpc import RESULT, check
from verify_service import verify

CHANGES=(
    ('IPC dictionary matches reference bytes and rejects invalid fields',''),
    ('IPC discovered two idle services','IPC discovered one idle service'),
    ('wrong type caused zero launches','wrong type caused one launch'),
    ('DYN Child +load',''),
    ('DYN main entered','DYN main entered\nDYN main entered'),
    ('shared one Objective-C process','used separate processes'),
    ('IPC scale stayed live while probe retired',''),
    ('IPC fresh probe returned 75','IPC fresh probe returned 74'),
    ('IPC manager reaped three on-demand workers',''),
)

if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve(),'xpc',['manager','client','scale'],check,RESULT,CHANGES)
