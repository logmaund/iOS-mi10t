"""Confirm that the guest log validator distinguishes execution from signing."""
from pathlib import Path
import sys
from run import check

out=Path(sys.argv[1]).resolve()/'storage-lab/arm64e'
count=0
for cpu in ('max','cortex-a55'):
    text=(out/(cpu+'.log')).read_text(errors='replace')
    check(text,cpu)
    cases=[('ABI arm64e entered',''),('ABI four calls passed','unconfirmed'),
           ('representations identical','representations distinct'),
           ('exited with 66','exited with 90'),('ARCH finished',''),
           ('ARCH arm64e','panic(cpu 0)')]
    if cpu=='cortex-a55': cases.append(('a64emu:',''))
    for original,alternative in cases:
        try:
            check(text.replace(original,alternative),cpu)
        except ValueError:
            count+=1
        else:
            raise AssertionError((cpu,original))
print('PASS',count,'altered logs rejected')
