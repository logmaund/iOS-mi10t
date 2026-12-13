"""Exercise both USB Test 03 return modes in QEMU without Qualcomm USB."""
from pathlib import Path
import os,subprocess,sys

lab=Path(sys.argv[1]).resolve()
out=lab/'usb-log03'
os.environ['QEMU_MEMORY']='3072M'
for mode in ('qemu','bolt','qemu-timer'):
    log=out/(mode+'.log')
    marker='Razer display or timer mismatch' if mode=='bolt' else 'XNU returned'
    subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until',marker,
                    '--seconds','65','--log',log,out/(mode+'.efi')],cwd=lab,check=True)
    data=log.read_bytes()
    if mode=='qemu':
        required=[b'STOPPED AT CHECKPOINT 21',b'POST back in UEFI',b'POST confirmed checkpoint 21']
        forbidden=[b'loader_return_after=',b'a shell on the console']
    elif mode=='qemu-timer':
        required=[b'loader_return_after=15',b'a shell on the console',b'BOLT timer marker in kernel log']
        forbidden=[b'POST confirmed checkpoint 21']
    else:
        required=[b'Razer display or timer mismatch']
        forbidden=[b'jumping to',b'POST confirmed checkpoint 21']
    if not all(x in data for x in required) or any(x in data for x in forbidden):
        raise RuntimeError('Unexpected result in '+str(log))
    print('PASS',mode,flush=True)
