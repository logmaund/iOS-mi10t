"""Receive exactly one completed Bolt log via the loader's read-only USB interface."""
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

def main():
    os.umask(0o077)
    path=Path.home()/'.local/share/bolt-xnu/usb-log/captures'
    path.mkdir(mode=0o700,parents=True,exist_ok=True)
    until=time.monotonic()+210
    print('Waiting for boltlog01',flush=True)
    while time.monotonic()<until:
        found=subprocess.check_output(['fastboot','devices'],text=True,timeout=5)
        if [line.split() for line in found.splitlines() if line.strip()]==[['boltlog01','fastboot']]:
            dest=path/(datetime.now().strftime('%Y%m%d-%H%M%S-%f')+'.partial')
            print('Direct USB log endpoint found',flush=True)
            subprocess.run(['fastboot','-s','boltlog01','get_staged',dest],check=True,timeout=45)
            data=dest.read_bytes()
            n,timer,darwin=inspect(data)
            dest=dest.rename(dest.with_suffix('.log'))
            print(dest,'kernel bytes',n,'timer',timer,'Darwin banner',darwin,
                  'SHA256',hashlib.sha256(data).hexdigest(),flush=True)
            return
        time.sleep(.6)
    sys.exit('No log endpoint detected')

if __name__=='__main__':
    main()
