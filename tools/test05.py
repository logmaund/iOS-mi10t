"""Check the reconstructed USB disk in disposable QEMU guests. No physical I/O."""
import json, os, re, select, socket, struct, subprocess, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from check import ROOT
here=ROOT/'out/test05'
stage=here/'esp32'
bios=Path(subprocess.check_output(['brew','--prefix','qemu'],text=True).strip())/'share/qemu/edk2-aarch64-code.fd'
if not __debug__: raise RuntimeError('Assertions must be enabled')

def request(io, name, **kw):
    io.write((json.dumps(dict(execute=name,arguments=kw))+'\n').encode())
    while True:
        item=json.loads(io.readline())
        if 'error' in item: raise RuntimeError(item)
        if 'return' in item: return item['return']

def guest(ram, display=True, hotplug=False):
    tag=str(ram)+('-no-gop' if not display else '')+('-hotplug' if hotplug else '')
    log=bytearray()
    def wait(pattern,seconds=40):
        offset=len(log)
        until=time.monotonic()+seconds
        while (left:=until-time.monotonic())>0 and select.select([vm.stdout],[],[],left)[0]:
            data=os.read(vm.stdout.fileno(),8192)
            if not data: break
            log.extend(data)
            match=re.search(pattern,log[offset:])
            if match: return match
        raise RuntimeError(tag+' missing '+repr(pattern)+' '+repr(log[-450:]))
    def send(cmd,pattern):
        vm.stdin.write(cmd+b'\r')
        vm.stdin.flush()
        return wait(pattern)
    with tempfile.TemporaryDirectory(dir='/tmp') as tmp:
        path=Path(tmp)/'qmp'
        args=['qemu-system-aarch64','-machine','virt,accel=tcg','-cpu','cortex-a72','-m',str(ram),
              '-bios',str(bios),'-display','none','-monitor','none','-serial','stdio','-nic','none',
              '-no-reboot','-drive',f'if=none,id=esp,format=raw,readonly=on,file={stage}/reconstructed.img',
              '-device','qemu-xhci,id=xhci','-qmp',f'unix:{path},server=on,wait=off']
        args+=['-trace',f'enable=scsi_disk_dma_command_READ,file={here}/reads-{tag}.log']
        if display: args+=['-device','ramfb']
        if not hotplug: args+=['-device','usb-storage,drive=esp']
        with subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as vm:
            try:
                for i in range(100):
                    if path.exists(): break
                    time.sleep(0.025)
                with socket.socket(socket.AF_UNIX) as sock:
                    sock.settimeout(6)
                    sock.connect(str(path))
                    io=sock.makefile('rwb',buffering=0)
                    assert 'QMP' in json.loads(io.readline())
                    request(io,'qmp_capabilities')
                    if hotplug:
                        wait(b'Shell>')
                        request(io,'device_add',driver='usb-storage',drive='esp',id='testdisk',bus='xhci.0')
                        time.sleep(3)
                        send(b'map -r',b'Shell>')
                        label=re.search(rb'\b(FS\d+):',log,re.I)
                        assert label,log[-600:]
                        vm.stdin.write(label[1]+br':\EFI\BOOT\BOOTAA64.EFI'+b'\r')
                        vm.stdin.flush()
                    wait(b'RAZER DISPLAY 05')
                    progress=[]
                    if display:
                        until=time.monotonic()+8
                        while time.monotonic()<until:
                            request(io,'screendump',filename=tmp+'/screen.ppm')
                            ppm=Path(tmp+'/screen.ppm').read_bytes()
                            header,geometry,maximum,rgb=ppm.split(b'\n',3)
                            assert header==b'P6' and maximum==b'255'
                            w,h=map(int,geometry.split())
                            x=(w-480)//2
                            y=h//2
                            colors=[rgb[3*(y*w+x+48+96*j):3*(y*w+x+49+96*j)] for j in range(5)]
                            for step in range(1,6):
                                if colors==[b'\0\xff\xff' if step<5 else b'\0\xff\0']*step + [bytes(3)]*(5-step):
                                    if not progress or progress[-1]!=step:
                                        progress.append(step)
                            if progress==[1,2,3,4,5]:break
                            time.sleep(0.16)
                    wait(b'Returning to firmware.')
                    assert b'Status card unavailable' not in log
                    if display:
                        assert b'PASS 05' in log and progress==[1,2,3,4,5], (progress,log[-320:])
                    else:
                        assert b'STOP  NoGop' in log and b'PASS 05' not in log
                    print(tag,'display steps',progress,flush=True)
            finally:
                vm.terminate()
                try: vm.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    vm.kill()
                    vm.wait()
                (here/f'display-{tag}.log').write_bytes(log)


def check_reads():
    disk=(stage/'reconstructed.img').read_bytes()
    markers=[disk.index(label)//512 for label in (b'PASS05.TXT Frame',b'STOP05.TXT Check')]
    for name in ('512','1024-hotplug','512-no-gop'):
        text=(here/f'reads-{name}.log').read_text()
        reads=[(int(start),int(count)) for start,count in re.findall(r'sector (\d+), count (\d+)',text)]
        seen=[any(start<=lba<start+count for start,count in reads) for lba in markers]
        assert seen==[name!='512-no-gop',name=='512-no-gop'],(name,seen)
        print(name,'observed only', 'PASS05' if seen[0] else 'STOP05')

if __name__=='__main__':
    subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=here,check=True)
    with ThreadPoolExecutor(3) as pool:
        cases=[pool.submit(guest,*case) for case in [(512,), (1024,True,True), (512,False)]]
        for job in cases: job.result()
    check_reads()
    print('QEMU screen and return checks passed')
