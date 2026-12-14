"""Check Mach IPC images, results and negative transcript controls."""
from pathlib import Path
import sys
from test_mach import RESULT, check
from verify_service import verify

CHANGES=(
    ('IPC private bootstrap installed',''),
    ('IPC registered org.darwin.scale',''),
    ('DYN Child +load',''),
    ('duplicate declined','duplicate replaced'),
    ('near miss rejected','near miss accepted'),
    ('two send rights delivered','one send right delivered'),
    ('IPC direct replies 12, 24 and 40 verified','IPC direct replies 12, 24 and 41 verified'),
    ('IPC lookup after exit returned missing',''),
    ('IPC both names retired after two generations',''),
)

if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve(),'mach',['registry','client','scale'],check,RESULT,CHANGES)
