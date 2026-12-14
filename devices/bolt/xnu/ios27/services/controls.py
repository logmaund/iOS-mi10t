"""Offline controls for pipe-based process supervision."""
import sys
from pathlib import Path
from test_services import RESULT, check
from verify_service import verify

CHANGES=(
    ('JOB one new process returned 12 and 40','JOB one new process returned 12 and 41'),
    ('JOB exit 75 confirmed, retrying once',''),
    ('DYN request rejected','DYN two jobs complete'),
    ('JOB retry limit reached','JOB exit 75 confirmed, retrying once'),
    ('JOB five child exit events matched wait4',''),
)

if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve(),'services',['supervisor'],check,RESULT,CHANGES)
