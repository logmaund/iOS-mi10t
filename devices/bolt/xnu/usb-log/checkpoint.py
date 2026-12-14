"""Exercise USB Test 04 and the normal shell in QEMU without Qualcomm USB."""
from pathlib import Path
import os,subprocess,sys
from userspace import verify, verify_pid1

lab=Path(sys.argv[1]).resolve()
from profiles import test_number
test=test_number(sys.argv[2:])
timer=test>=6
pid1=test>=5
out=lab/f'usb-log{test:02}'
os.environ['QEMU_MEMORY']='3072M'
for mode in ('qemu','bolt','qemu-normal'):
    log=out/(mode+'.log')
    marker='Razer display or timer mismatch' if mode=='bolt' else ('a shell on the console' if mode=='qemu-normal' else 'XNU returned')
    commands=['--type','fork\npipe bolt04\nmach 64\nkevent 2\n','--after','2'] if mode=='qemu-normal' else []
    subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until',marker,
                    '--seconds','65','--log',log,*commands,out/(mode+'.efi')],cwd=lab,check=True)
    data=log.read_bytes()
    if timer and mode=='qemu' and b'virtual timer on PPI 27' not in data:
        raise ValueError('QEMU timer changed or missing')
    if mode=='qemu' and pid1:
        required=[b'bolt_diag=5 ',b'POST back in UEFI',b'POST PID 1 log ready',b'CPU halted']
        forbidden=[b'panic(cpu',b'a shell on the console',b'STOPPED AT CHECKPOINT']
        print('Timer ms',verify_pid1(data, dynamic=(test>=8), multi=(test>=9), runtime=(test>=10), workers=(test==11)))
    elif mode=='qemu':
        required=[b'STOPPED AT CHECKPOINT 80',b'POST back in UEFI',b'POST confirmed checkpoint 80 and init log']
        forbidden=[b'loader_return_after=',b'a shell on the console']
    elif mode=='qemu-normal':
        required=[b'a shell on the console', b'Darwin Kernel Version']
        verify(data)
        forbidden=[b'POST confirmed',b'loader_return_after=',b'STOPPED AT CHECKPOINT',b'BOLT05 BEGIN',b'bolt_diag=5']
        if test==11: forbidden.extend([b'BOLT11 exec ',b'WORK '])
    else:
        required=[b'Razer display or timer mismatch']
        forbidden=[b'jumping to',b'POST confirmed checkpoint 80 and init log']
    if not all(x in data for x in required) or any(x in data for x in forbidden):
        raise RuntimeError('Unexpected result in '+str(log))
    print('PASS',mode,flush=True)
