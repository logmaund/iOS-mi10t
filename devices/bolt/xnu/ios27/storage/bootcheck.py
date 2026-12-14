"""Boot the combined GPT in QEMU. All writable guest state goes to temporary files."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time
import run

def usb(path,index):
    if path.is_symlink() or not path.is_file() or ',' in str(path):
        raise ValueError(path)
    return ['-drive',f'if=none,id=stick{index},format=raw,readonly=on,file={path}',
            '-device',f'usb-storage,drive=stick{index},removable=on,port={index},bootindex={index}']

def test(out,mode,*,probe=None):
    if (mode=='userspace')!=(probe is not None):
        raise ValueError('Use userspace/check.py for the resolver test')
    image=out/'qemu-usb-boot.img'
    use_overlay=mode in ('writable','proxy')
    if mode in ('proxy','userspace'):
        import stick
        builder=stick.proxy_firmware if mode=='proxy' else stick.firmware
        efi=run.build(out.parent,True,stick=builder,probe=probe)
    log=out/f'stick-{mode}.log'
    firmware=Path('/opt/homebrew/share/qemu/edk2-aarch64-code.fd')
    wanted={'single':'IOSVOL end','userspace':'IOSVOL end','duplicate':'IOSVOL end',
            'writable':'IOSUSB refusing handoff','proxy':'IOSVOL end',
            'onecore':'IOSUSB no idle second core','missing':'IOSUSB refusing handoff'}[mode]
    with tempfile.TemporaryDirectory(dir=out) as td:
        nvram=Path(td)/'vars.fd'
        with nvram.open('xb') as f:
            f.truncate(64*1024**2)
        cmd=['qemu-system-aarch64','-M','virt,gic-version=3','-cpu','cortex-a76',
             '-smp','1' if mode=='onecore' else '2','-m','3072M','-accel','tcg,tb-size=384',
             '-drive',f'if=pflash,format=raw,readonly=on,file={firmware}',
             '-drive',f'if=pflash,format=raw,file={nvram}',
             '-device','qemu-xhci','-device','virtio-rng-pci','-device','ramfb',
             '-nic','none','-display','none','-monitor','none','-serial','stdio','-no-reboot']
        if mode in ('missing','proxy','userspace'):
            import disk
            clone=Path(td)/'fixture.img'
            if image.is_symlink() or not image.is_file(): raise ValueError(image)
            subprocess.run(['/bin/cp','-c',image,clone],check=True)
            if clone.samefile(image): raise ValueError('Clone isolation')
            clone.chmod(0o600)
            with clone.open('r+b') as f:
                if mode=='missing':
                    f.seek(disk.layout()[0][2][2]*512)
                    f.write(bytes(4096))
                else:
                    fat=Path(td)/'variant.fat'
                    stick.make_fat(fat,efi)
                    f.seek(stick.OFFSET)
                    f.write(fat.read_bytes())
            clone.chmod(0o400)
            image=clone
        if use_overlay:
            # Only the temporary overlay is writable. No USB passthrough.
            if image.is_symlink() or not image.is_file(): raise ValueError(image)
            overlay=Path(td)/'ephemeral.qcow2'
            subprocess.run(['qemu-img','create','-q','-f','qcow2','-F','raw','-b',image,overlay],check=True)
            cmd+=['-drive',f'if=none,id=stick1,format=qcow2,file={overlay}',
                  '-device','usb-storage,drive=stick1,removable=on,port=1,bootindex=1']
        else:
            cmd+=usb(image,1)
        if mode in ('duplicate','missing'):
            cmd+=usb(out/'ios27-readonly.img',2)
        with log.open('wb') as stream:
            process=subprocess.Popen(cmd,cwd=td,stdin=subprocess.DEVNULL,stdout=stream,stderr=subprocess.STDOUT)
            try:
                deadline=time.monotonic()+75
                while process.poll() is None and time.monotonic()<deadline:
                    text=log.read_bytes()
                    if any(x in text for x in [b'IOSVOL end',b'STOP:',b'panic(cpu',b'IOSUSB refusing handoff']):
                        time.sleep(1)
                        break
                    time.sleep(0.4)
            finally:
                if process.poll() is None:
                    process.terminate()
                    try: process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()
        if use_overlay:
            extents=json.loads(subprocess.check_output(['qemu-img','map','--output=json',overlay]))
            if not extents or any(m['depth']==0 for m in extents):
                raise ValueError('Overlay contains guest writes')
            # Control: a known single sector write to the throwaway overlay must be detectable.
            subprocess.run(['qemu-io','-f','qcow2','-c','write -P 0x5a 0 512',overlay],
                           stdout=subprocess.DEVNULL,check=True)
            control=json.loads(subprocess.check_output(['qemu-img','map','--output=json',overlay]))
            if not any(m['depth']==0 and m['start']==0 and m['data'] for m in control):
                raise ValueError('Unable to detect the control write')
            print('PASS empty guest overlay and detected subsequent host control write',flush=True)
    text=log.read_text(errors='replace')
    def require(marker):
        if marker not in text: raise ValueError(f'{mode} missing {marker} in {log}')
    require(wanted)
    if mode!='onecore':
        require('IOSUSB boot source confirmed')
        require('IOSUSB second core available')
    if mode in ('duplicate','missing'):
        if text.count('IOSUSB ignored other bus or port')!=3:
            raise ValueError('Expected rejection of three partitions on the second port')
    if mode=='proxy' and text.count('IOSUSB read-only adapter, source readonly 0')!=3:
        raise ValueError('Expected three read-only adapters on writable media')
    if mode in ('single','duplicate','proxy','userspace'):
        run.verify(log)
    else:
        if mode=='missing': require('IOSVOL incomplete mask 3')
        if mode=='writable':
            require('IOSVOL incomplete mask 0')
            require('size 512 readonly 0')
        if any(x in text for x in ('Darwin Kernel Version','IOSVOL begin','IOSVOL 3 read-only disks','panic(cpu')):
            raise ValueError('Unexpected handoff')
    print('PASS',mode,log,flush=True)

if __name__=='__main__':
    os.umask(0o077)
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('lab',type=Path)
    ap.add_argument('modes',nargs='*')
    options=ap.parse_args()
    for mode in options.modes or ['single','duplicate','missing','onecore','writable','proxy']:
        test(options.lab.resolve()/'storage-lab',mode)
