"""Check the reconstructed USB disk in disposable QEMU guests. No physical I/O."""
import hashlib, json, os, re, select, socket, struct, subprocess, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from check import decode, ROOT
here=ROOT/'out/test04'
stage=here/'esp32'
bios=Path(subprocess.check_output(['brew','--prefix','qemu'],text=True).strip())/'share/qemu/edk2-aarch64-code.fd'
mib=1<<20
size=16384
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
                    match=wait(rb'Staged at 0x([0-9a-f]{16})|STOP  (\w+)\r')
                    assert b'RAZER UNIXNU TEST 04' in log
                    if match[2]:
                        assert (ram==128 and match[2]==b'NoAlignedWindow') or (not display and match[2]==b'NoGop'),match[2]
                        wait(b'Returning to firmware.')
                        assert b'PASS' not in log
                        print(tag,match[2],flush=True)
                        return
                    assert ram>=512 and display
                    pa=int(match[1],16)
                    assert 0x40000000<=pa and pa+size<=0x40000000+ram*mib
                    # Only the initialized test tree and argument pages, in our disposable VM.
                    request(io,'pmemsave',val=pa,size=size,filename=tmp+'/test.bin')
                    raw=(Path(tmp)/'test.bin').read_bytes()
                    wait(b'PASS 04  Args, GOP, tree and RAM release')
                    wait(b'Returning to firmware.')
                    request_data={'tag':tag,'address':pa,'sha256':hashlib.sha256(raw).hexdigest()}
                    verify(raw,pa,ram)
                    print(request_data,flush=True)
                    return request_data
            finally:
                vm.terminate()
                try: vm.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    vm.kill()
                    vm.wait()
                (here/f'handoff-{tag}.log').write_bytes(log)

def verify(raw,pa,ram):
    assert len(raw)==size
    rev,ver,virt,base,length,top=struct.unpack_from('<HH4x4Q',raw)
    assert (rev,ver,virt)==(2,2,0xfffffff004000000)
    assert length==256*mib and base%(2*mib)==0
    assert 0x40000000<=base and base+length<=0x40000000+ram*mib
    assert pa==base+8*mib and top==pa+size
    fb,display,row,w,h,depth=struct.unpack_from('<6Q',raw,40)
    assert fb and (display,row,w,h,depth)==(1,3200,800,600,32)
    assert fb+row*h<=base or fb>=base+length
    machine,tree,n=struct.unpack_from('<I4xQI',raw,88)
    assert machine==0 and tree-virt+base==pa+4096 and n==12152
    assert raw[108:1132]==b'-v'+bytes(1022)
    assert struct.unpack_from('<QQ',raw,1136)==(0,length)
    assert not any(raw[1152:4096]) and not any(raw[4096+n:])
    nodes=decode(raw[4096:4096+n])
    template=decode((here/'template.adt').read_bytes())
    template['/chosen']['dram-base']=struct.pack('<Q',base)
    template['/chosen']['dram-size']=struct.pack('<Q',length)
    assert nodes==template
    assert b'razer,bolt' in nodes['']['compatible'].split(b'\0')
    assert nodes['/psci']['method']==b'smc\0'
    for i in range(8):
        cpu=nodes[f'/cpus/cpu{i}']
        assert struct.unpack('<I',cpu['reg'])==(i*256,)
        assert struct.unpack('<I',cpu['timebase-frequency'])==(19200000,)
    child,phys,span=struct.unpack('<3Q',nodes['/arm-io']['ranges'])
    off,ds,red,rs=struct.unpack('<4Q',nodes['/arm-io/intc']['reg'])
    assert child==0 and off+ds<=span and red+rs<=span
    assert (phys+off,ds,phys+red,rs)==(0x17a00000,65536,0x17a60000,1048576)


if __name__=='__main__':
    subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=here,check=True)
    assert (stage/'reconstructed.img').read_bytes().count((here/'test04.efi').read_bytes())==1
    with ThreadPoolExecutor(4) as pool:
        cases=[pool.submit(guest,*case) for case in [(512,), (1024,True,True), (128,), (512,False)]]
        results=[case.result() for case in cases]
    assert results[0] and results[1] and not results[2] and not results[3]
    print('All four QEMU cases passed')
