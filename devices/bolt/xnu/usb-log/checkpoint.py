"""Exercise USB Test 04 and the normal shell in QEMU without Qualcomm USB."""
from pathlib import Path
import os,re,subprocess,sys

lab=Path(sys.argv[1]).resolve()
out=lab/'usb-log04'
os.environ['QEMU_MEMORY']='3072M'
for mode in ('qemu','bolt','qemu-normal'):
    log=out/(mode+'.log')
    marker='Razer display or timer mismatch' if mode=='bolt' else ('a shell on the console' if mode=='qemu-normal' else 'XNU returned')
    commands=['--type','fork\npipe bolt04\nmach 64\nkevent 2\n','--after','2'] if mode=='qemu-normal' else []
    subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until',marker,
                    '--seconds','65','--log',log,*commands,out/(mode+'.efi')],cwd=lab,check=True)
    data=log.read_bytes()
    if mode=='qemu':
        required=[b'STOPPED AT CHECKPOINT 80',b'POST back in UEFI',b'POST confirmed checkpoint 80 and init log']
        forbidden=[b'loader_return_after=',b'a shell on the console']
    elif mode=='qemu-normal':
        required=[b'a shell on the console', b'Darwin Kernel Version']
        for check in (rb'fork: child \d+ saw 2 in its copy, the parent still 1',
                      rb'pipe: 7 bytes from pid \d+: bolt04',
                      rb'mach: 64 messages to itself through a port,',
                      rb'kevent: 2 timer events of 50 ms in \d+ ms; a pipe with 5 bytes in it is readable'):
            if not re.search(check,data):
                raise RuntimeError('Missing userspace result: '+repr(check))
        forbidden=[b'POST confirmed',b'loader_return_after=',b'STOPPED AT CHECKPOINT']
    else:
        required=[b'Razer display or timer mismatch']
        forbidden=[b'jumping to',b'POST confirmed checkpoint 80 and init log']
    if not all(x in data for x in required) or any(x in data for x in forbidden):
        raise RuntimeError('Unexpected result in '+str(log))
    print('PASS',mode,flush=True)
