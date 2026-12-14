"""Compare success, missing file, mismatched file and missing argument on the same QEMU boot."""
import os, re, subprocess, sys
from pathlib import Path
lab=Path(sys.argv[1]).resolve()
out=lab/'usb-log10'
cases=[(' /etc/ios-target',0),(' /etc/absent',18),(' /etc/motd',22),('',11)]
log=out/'runtime-control.log'
cmd=''.join('fork /bin/bolt-c'+name+'\n' for name,_ in cases)
subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until','a shell on the console',
                '--type',cmd,'--seconds','60','--after','4','--log',log,
                out/'payload/packed/qemu/EFI/BOOT/BOOTAA64.EFI'],
               cwd=lab,env=dict(os.environ,QEMU_MEMORY='3072M'),check=True)
data=log.read_bytes().replace(b'\r',b'')
success=b'BOLT10 Darwin C OK | page 16384 | target iPhone13,1 27.0.1 24A446\n'
parts=data.split(b'# fork /bin/bolt-c')[1:]
if len(parts)!=len(cases) or data.count(success)!=1 or b'panic(cpu' in data:
    raise ValueError('Incomplete or unexpected console log')
for part,(arg,code) in zip(parts,cases):
    if not part.startswith(arg.encode()+b'\n') or (success in part)!=(code==0):
        raise ValueError(arg)
    if re.findall(rb'fork: child \d+ ran it and exited with (\d+)\n',part)!=[str(code).encode()]:
        raise ValueError(part[:200])
    print('PASS',repr(arg),code)
