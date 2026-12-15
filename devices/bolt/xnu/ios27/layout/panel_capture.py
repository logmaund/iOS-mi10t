"""Read only the loader's headless panel after a guest IOSurface swap."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import json, re, socket, struct, tempfile, time, zlib
from frameworks import need


def encode(raw,phone):
    w,h,pitch=phone.width,phone.height,phone.stride
    need(len(raw)==pitch*h,'Panel extent')
    scan=bytearray()
    for y in range(h):
        src=raw[y*pitch:y*pitch+w*4]
        row=bytearray(w*3)
        for channel in range(3):
            row[channel::3]=src[2-channel::4]
        scan.append(0)
        scan.extend(row)
    def chunk(tag,data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+
            chunk(b'IDAT',zlib.compress(scan,3))+chunk(b'IEND',b''))


def panel_base(text,phone):
    addresses=re.findall(r'^PANEL address ([0-9a-fA-F]+)$',text,re.M)
    need(len(addresses)==1,'Expected one panel address')
    base=int(addresses[0],16)
    size=phone.stride*phone.height
    need(base%16384==0 and 0x40000000<=base<=0x40000000+phone.memory*1048576-size,'Panel address')
    return base


def capture_boot(boot,lab,image,cpu,log,phone,disk,seconds):
    png=log.with_suffix('.png')
    png.unlink(missing_ok=True)
    log.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory(dir='/tmp') as folder, ThreadPoolExecutor(1) as pool:
        path=Path(folder)/'panel.sock'
        output=Path(folder)/'panel.bgra'
        task=pool.submit(boot,lab,image,cpu,log,memory=phone.memory,disk=disk,seconds=seconds,panel_socket=path)
        while not task.done():
            time.sleep(0.08)
            if not log.exists(): continue
            text=log.read_text(errors='replace')
            if 'WINDOW owner submitted' not in text or 'MiniIOMobileFramebuffer: swap 2 layer' not in text: continue
            base=panel_base(text,phone)
            size=phone.stride*phone.height
            with socket.socket(socket.AF_UNIX) as sock:
                sock.settimeout(10)
                sock.connect(str(path))
                with sock.makefile('rb') as f:
                    need('QMP' in json.loads(f.readline()),'QMP greeting')
                    def execute(cmd,**args):
                        sock.sendall(json.dumps(dict(execute=cmd,arguments=args)).encode()+b'\n')
                        while True:
                            result=json.loads(f.readline())
                            if 'event' in result: continue
                            need('return' in result,str(result))
                            return
                    execute('qmp_capabilities')
                    execute('pmemsave',val=base,size=size,filename=str(output))
            png.write_bytes(encode(output.read_bytes(),phone))
            break
        text=task.result()
        need(png.is_file(),'Missing panel capture '+log.name)
        return text


# RGB scanlines (including the zero filter byte), independent of the zlib
# encoder version. These are the reviewed frames with both indicators on.
FRAMES={
    'apollo':'80b9fe4c505381d7df1d130eb00211b5a0552e6de4b146355c09ef00d6e96033',
    'bolt':'f9011dd0c8ac632e0fe7d55b0d7f01f8c4c30ed5922031fb8137e501572dd9f4',
}


# Same background with the three guest layers after the second transaction.
COMPOSED={
    'apollo':'ccd957cee5e72e4753c33f95beedbfece102c7443431dd3a247518ad976fe5b6',
    'bolt':'faaecf073004aa56715dab7d084d2b252e41fa8932b906bd71a73c5276bd79da',
}


def verify_frame(data,phone,composition=False):
    import hashlib
    w,h=phone.width,phone.height
    need(data[:8]==b'\x89PNG\r\n\x1a\n' and data[12:16]==b'IHDR' and
         data[16:29]==struct.pack('>IIBBBBB',w,h,8,2,0,0,0),'Panel geometry')
    need(data[37:41]==b'IDAT' and data[-12:]==b'\0\0\0\0IEND\xaeB\x60\x82' and
         struct.unpack('>I',data[33:37])[0]==len(data)-57,'Panel encoding')
    for chunk in (data[12:33],data[37:-12]):
        need(zlib.crc32(chunk[:-4])==struct.unpack('>I',chunk[-4:])[0],'Panel checksum')
    scan=zlib.decompress(data[41:-16])
    if composition:
        # Interior samples avoid the framebuffer scaler's filtered edges.
        for x,y,rgb in [(420,1624,'75e9ca'),(473,1602,'fff1d9'),(520,1585,'3c4050')]:
            pos=((2*y+1)*h//4872)*(w*3+1)+1+((2*x+1)*w//2250)*3
            need(scan[pos:pos+3].hex()==rgb,f'Layer pixel {x}, {y}')
    need(hashlib.sha256(scan).hexdigest()==(COMPOSED if composition else FRAMES)[phone.name],'Unexpected panel pixels '+phone.name)


def verify_panels(work,composition=False):
    from phone_pair import targets
    from test_layout import MATRIX
    total=0
    for mode,cpus in MATRIX.items():
        for phone,cpu in targets(cpus):
            log=work/f'{mode}-{phone.name}-{cpu}.log'
            verify_frame(log.with_suffix('.png').read_bytes(),phone,composition)
            text=log.read_text(errors='replace')
            panel_base(text,phone)
            marker='WINDOW owner submitted 2 IOSurface swaps'
            owner_start=text.find('REUSE second exited 57, restarting alone')
            need(text.count(marker)==1 and 0<=owner_start<text.find(marker) and
                 owner_start<text.find('MiniIOMobileFramebuffer: swap 1 layer'),
                 'Display ownership '+log.name)
            swaps=re.findall(r'^MiniIOMobileFramebuffer: swap (\d+) layer 0: surface (\d+) '
                             r"\(1125x2436 'BGRA'\) from 0,0 1125x2436 to 0,0 1125x2436, layers set 0xf$",
                             text,re.M)
            need(swaps==[(str(i+1),str(i//2+1)) for i in range(2)],'Window swaps '+log.name)
            total+=1
    print('PASS',total,'panel captures with two full-size swaps each')
