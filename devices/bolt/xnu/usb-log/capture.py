"""Receive a preflight marker followed by checkpoint proof or a completed Bolt log via the loader's read-only USB interface."""
from pathlib import Path
from datetime import datetime
import hashlib,os,subprocess,sys,time

def inspect(data):
    start=b'\n== KERNEL LOG ==\n'
    end=b'\n== END OF LOG ==\n'
    if not 0<len(data)<=2097152 or start not in data or not data.endswith(end):
        raise ValueError('Missing or incomplete kernel log section')
    loader,kernel=data[:-len(end)].split(start,1)
    if b'USB log test selected' not in loader or not kernel:
        raise ValueError('Unexpected loader or empty kernel log')
    return len(kernel),b'loader_return_after expired' in kernel,b'Darwin Kernel Version' in kernel

DEVICE='boltlog03'
PRE=b'BOLT03 PRE CHECKPOINT 21\n'
POST=b'BOLT03 POST CHECKPOINT 21 OK\n'
TIMER=b'BOLT03 PRE TIMED LOG\n'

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
    if mode not in (PRE,TIMER):
        raise ValueError('Unexpected PRE response, stopping')
    proof.rename(proof.with_suffix(''))
    print('PRE verified.', 'Checkpoint 21' if mode==PRE else 'Timed log',flush=True)
    # Keep the host from issuing USB requests while XNU owns the only CPU.
    pause(8 if mode==PRE else 24)
    dest=path/(stamp+'.partial')
    data=fetch(dest,timeout=75)
    if mode==PRE:
        if data!=POST:
            raise ValueError('No verified return from XNU checkpoint 21')
        dest=dest.rename(dest.with_suffix('.post'))
        print('POST verified. XNU reached checkpoint 21 and returned to UEFI.',dest,flush=True)
        return dest
    n,timer,darwin=inspect(data)
    dest=dest.rename(dest.with_suffix('.log'))
    print('POST verified',dest,'kernel bytes',n,'timer',timer,'Darwin banner',darwin,
          'SHA256',hashlib.sha256(data).hexdigest(),flush=True)
    return dest

if __name__=='__main__':
    os.umask(0o077)
    path=Path.home()/'.local/share/bolt-xnu/usb-log03/captures'
    path.mkdir(mode=0o700,parents=True,exist_ok=True)
    try:
        capture(path)
    except (RuntimeError,ValueError,subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
