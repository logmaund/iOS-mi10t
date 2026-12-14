"""Receive a preflight marker followed by a completed Bolt log via the loader's read-only USB interface."""
from pathlib import Path
from datetime import datetime
import hashlib,os,re,subprocess,sys,time

def inspect(data, pid1=False):
    start=b'\n== KERNEL LOG ==\n'
    end=b'\n== END OF LOG ==\n'
    if not 0<len(data)<=2097152 or start not in data or not data.endswith(end):
        raise ValueError('Missing or incomplete kernel log section')
    loader,kernel=data[:-len(end)].split(start,1)
    expected=b'bolt_diag=5 ' if pid1 else b'STOPPED AT CHECKPOINT 80'
    if b'USB log test selected' not in loader or expected not in loader:
        raise ValueError('Unexpected loader result')
    lengths=re.findall(rb'(?m)^kernel returned: log at [0-9a-fA-F]+, ([0-9]+) bytes\r?$',loader)
    if lengths!=[str(len(kernel)).encode()]:
        raise ValueError('Kernel log size differs from loader count')
    if (not pid1 and not kernel.endswith(MARK)) or INIT not in kernel or b'--- kernel message buffer ---' not in kernel:
        raise ValueError('Missing init, kernel message buffer or checkpoint')
    if b'panic(cpu' in kernel or b'--- panic buffer ---' in kernel:
        raise ValueError('Unexpected panic')
    if TIMER and b'virtual timer on PPI 19' not in kernel:
        raise ValueError('Missing Bolt INTID 19 confirmation')
    if pid1:
        from userspace import verify_pid1
        elapsed=verify_pid1(kernel, dynamic=(TEST>=8), multi=(TEST>=9), runtime=(TEST>=10), workers=(TEST==11))
        if TEST==11:
            print('Workers passed. 128 jobs, four TLS destructors, 1024 synchronized increments, exit 0.')
        if TEST>=10:
            print('C runtime passed. Darwin page size 16384, APFS target label read, exit 0.')
        if TEST>=9:
            print('Shared library calls passed. Single 71, direct 95, indirect 42.')
        elif TEST==8:
            print('Dynamic Mach-O child exited with 71')
        print('PID 1 passed fork, separate Mach-O exec, pipe, Mach and kqueue. Timer ms',elapsed)
    return len(kernel),b'Darwin Kernel Version' in kernel

from profiles import test_number
def configure(options):
    global TEST,TIMER,PID1,DEVICE,PRE
    TEST=test_number(options)
    TIMER=TEST>=6
    PID1=TEST>=5
    DEVICE=f'boltlog{TEST:02}'
    PRE=f'BOLT{TEST:02} PRE PID 1\n'.encode() if PID1 else b'BOLT04 PRE CHECKPOINT 80\n'

configure(sys.argv[1:] if __name__=='__main__' else [])
MARK=b'\n--- BOLT04 checkpoint 80 after load_init_program ---\n'
INIT=b'load_init_program: attempting to load /sbin/launchd'

def receive(dest,timeout=210):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        found=subprocess.check_output(['fastboot','devices'],text=True,timeout=5)
        if [line.split() for line in found.splitlines() if line.strip()]==[[DEVICE,'fastboot']]:
            phase='PRE' if dest.name.endswith('.pre.partial') else 'POST'
            try:
                subprocess.run(['fastboot','-s',DEVICE,'get_staged',dest],check=True,timeout=45)
            except (subprocess.TimeoutExpired,subprocess.CalledProcessError) as exc:
                count=dest.stat().st_size if dest.exists() else 0
                reason='timed out' if isinstance(exc,subprocess.TimeoutExpired) else 'failed'
                raise RuntimeError(f'{phase} transfer {reason}, {count} unverified bytes') from exc
            if dest.stat().st_size>2097152:
                raise ValueError('Oversized transfer')
            return dest.read_bytes()
        time.sleep(.6)
    sys.exit('No matching log endpoint detected')

def capture(path,fetch=receive,pause=time.sleep):
    stamp=datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    proof=path/(stamp+'.pre.partial')
    print('Waiting for PRE from',DEVICE,flush=True)
    mode=fetch(proof)
    if mode!=PRE:
        raise ValueError('Unexpected PRE response, stopping')
    proof.rename(proof.with_suffix(''))
    print('PRE verified.', 'PID 1 requested' if PID1 else 'Checkpoint 80 requested',flush=True)
    # Keep the host from issuing USB requests while XNU owns the only CPU.
    pause(12)
    dest=path/(stamp+'.partial')
    data=fetch(dest,timeout=75)
    n,darwin=inspect(data,PID1)
    dest=dest.rename(dest.with_suffix('.log'))
    print('POST verified',dest,'kernel bytes',n,'mode',DEVICE,'Darwin banner',darwin,
          'SHA256',hashlib.sha256(data).hexdigest(),flush=True)
    return dest

if __name__=='__main__':
    os.umask(0o077)
    path=Path.home()/'.local/share/bolt-xnu'/f'usb-log{TEST:02}'/'captures'
    path.mkdir(mode=0o700,parents=True,exist_ok=True)
    try:
        capture(path)
    except (RuntimeError,ValueError,subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
