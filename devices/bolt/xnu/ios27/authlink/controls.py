"""Exercise both guest log checks with deliberately incorrect reports."""
from pathlib import Path
import sys
from guest import check


def run(lab):
    out=lab/'storage-lab/authlink'
    count=0
    for cpu in ('max','cortex-a55'):
        text=(out/(cpu+'.log')).read_text(errors='replace')
        check(text,cpu)
        cases=[('AUTH IA identical','AUTH IA distinct'),('AUTH DA identical','AUTH DA distinct'),
               ('AUTH stopped before binding',''),('exited with 74','exited with 57'),
               ('ARCH finished',''),('ARCH table','panic(cpu 0)'),('a shell on the console','')]
        if cpu=='cortex-a55':
            cases.append(('a64emu:',''))
        for original,altered in cases:
            try:
                check(text.replace(original,altered),cpu)
            except ValueError:
                count+=1
            else:
                raise AssertionError((cpu,original))
    print('PASS',count,'altered guest reports rejected')


if __name__=='__main__':
    run(Path(sys.argv[1]).resolve())
