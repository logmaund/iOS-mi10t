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
    first=paused=False
    sample=0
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
            root='WINDOW root SBHomeScreenViewController' in text
            if root and sample==0 and 'WINDOW root child width 375' in text:
                need('MiniIOMobileFramebuffer: swap 2 layer' not in text,'Missed first root frame')
                dest=log.with_suffix('.root-375.png')
                sample=1
            elif root and sample==1 and 'WINDOW root child width 750' in text:
                need('MiniIOMobileFramebuffer: swap 3 layer' not in text,'Missed second root frame')
                dest=log.with_suffix('.root-750.png')
                sample=2
            elif 'WINDOW visibility foreground' in text and not first:
                need('WINDOW visibility background' not in text,'Missed foreground capture')
                dest=log.with_suffix('.foreground.png')
                first=True
            elif 'WINDOW visibility background' in text and not paused:
                need(f'MiniIOMobileFramebuffer: swap {4 if root else 2} layer' not in text,'Missed background capture')
                dest=log.with_suffix('.background.png')
                paused=True
            elif 'WINDOW owner submitted' in text and f'MiniIOMobileFramebuffer: swap {4 if root else 2} layer' in text:
                dest=png
            else: continue
            output.unlink(missing_ok=True)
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
            dest.write_bytes(encode(output.read_bytes(),phone))
            if dest==png: break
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


def panel_scanlines(data,phone):
    w,h=phone.width,phone.height
    need(data[:8]==b'\x89PNG\r\n\x1a\n' and data[12:16]==b'IHDR' and
         data[16:29]==struct.pack('>IIBBBBB',w,h,8,2,0,0,0),'Panel geometry')
    need(data[37:41]==b'IDAT' and data[-12:]==b'\0\0\0\0IEND\xaeB\x60\x82' and
         struct.unpack('>I',data[33:37])[0]==len(data)-57,'Panel encoding')
    for chunk in (data[12:33],data[37:-12]):
        need(zlib.crc32(chunk[:-4])==struct.unpack('>I',chunk[-4:])[0],'Panel checksum')
    scan=zlib.decompress(data[41:-16])
    pitch=w*3+1
    need(len(scan)==pitch*h and not any(scan[::pitch]),'Panel scanlines')
    return scan


def verify_frame(data,phone,composition=False):
    import hashlib
    w,h=phone.width,phone.height
    scan=panel_scanlines(data,phone)
    if composition:
        # Interior samples avoid the framebuffer scaler's filtered edges.
        for x,y,rgb in [(420,1624,'75e9ca'),(473,1602,'fff1d9'),(520,1585,'3c4050')]:
            pos=((2*y+1)*h//4872)*(w*3+1)+1+((2*x+1)*w//2250)*3
            need(scan[pos:pos+3].hex()==rgb,f'Layer pixel {x}, {y}')
    need(hashlib.sha256(scan).hexdigest()==(COMPOSED if composition else FRAMES)[phone.name],'Unexpected panel pixels '+phone.name)


def verify_lifecycle(text):
    # Include presentation markers so duplicate deliveries must bracket the
    # correct surface state, not merely appear somewhere in a complete log.
    observed=[row for row in text.splitlines() if row.startswith(('WINDOW queue ','WINDOW visibility '))]
    expected=['queue willEnterForeground','queue didBecomeActive','visibility foreground',
              'queue didBecomeActive','queue duplicate ignored','queue willResignActive',
              'queue didEnterBackground','visibility background','queue didEnterBackground',
              'queue duplicate ignored','queue willEnterForeground','queue didBecomeActive',
              'visibility resumed']
    need(observed==['WINDOW '+row for row in expected],'Scene notification delivery order')


def verify_root_order(text):
    markers=['WINDOW queue willEnterForeground','WINDOW queue didBecomeActive',
             'WINDOW root SBHomeScreenViewController.loadView -> SBHomeScreenView -> layer',
             'MiniIOMobileFramebuffer: swap 1 layer','WINDOW root child width 375',
             'MiniIOMobileFramebuffer: swap 2 layer','WINDOW root child width 750',
             'MiniIOMobileFramebuffer: swap 3 layer','WINDOW visibility foreground']
    need(all(x in text for x in markers) and all(text.count(x)==1 for x in markers[2:]) and
         all(text.index(a)<text.index(b) for a,b in zip(markers,markers[1:])),'Root layout sequence')


def verify_root_pixels(log,phone):
    w,h=phone.width,phone.height
    def capture(width):
        image=log.with_suffix(f'.root-{width}.png').read_bytes()
        need(image[16:24]==struct.pack('>II',w,h),'Root capture geometry')
        raw=zlib.decompress(image[41:-16])
        need(len(raw)==h*(w*3+1),'Root capture scanlines')
        # Exhaustively check the interior on every scanline, excluding just
        # the two edge pixels that the emulator scaler may interpolate.
        edge=w*width//1125
        left=bytes.fromhex('38cba1')*(edge-1)
        right=bytes.fromhex('14233e')*(w-edge-1)
        for y in range(h):
            i=y*(w*3+1)
            need(raw[i]==0 and raw[i+1:i+1+len(left)]==left and
                 raw[i+1+3*(edge+1):i+1+3*w]==right,f'Root boundary {width} row {y}')
        return raw
    a,b=capture(375),capture(750)
    need(a!=b,'No visible change in root layout')


def verify_visibility(log,phone,text,root=False):
    markers=[f'MiniIOMobileFramebuffer: swap {3 if root else 1} layer','WINDOW visibility foreground',
             'WINDOW visibility background',f'MiniIOMobileFramebuffer: swap {4 if root else 2} layer',
             'WINDOW visibility resumed','WINDOW owner submitted 2 IOSurface swaps']
    need(all(text.count(m)==1 for m in markers) and
         all(text.index(x)<text.index(y) for x,y in zip(markers,markers[1:])),
         'Visibility and swap order '+log.name)
    start=log.with_suffix('.foreground.png').read_bytes()
    paused=log.with_suffix('.background.png').read_bytes()
    end=log.with_suffix('.png').read_bytes()
    need(start==paused and start!=end,'Background changed or resume missing '+log.name)
    # Sample the two event lights well inside their edges on the scaled panel.
    for image,second in [(start,'405376'),(end,'75e9ca')]:
        w,h=phone.width,phone.height
        need(image[16:24]==struct.pack('>II',w,h),'Visibility capture dimensions')
        scan=zlib.decompress(image[41:-16])
        need(len(scan)==h*(w*3+1),'Visibility scanlines')
        for x,rgb in [(898,'75e9ca'),(984,second)]:
            pos=(4361*h//4872)*(w*3+1)+1+((2*x+1)*w//2250)*3
            need(scan[pos:pos+3].hex()==rgb,'Visibility pixel '+log.name)


def verify_panels(work,composition=False,visibility=False,root=False):
    from phone_pair import targets
    from test_layout import MATRIX
    total=0
    for mode,cpus in MATRIX.items():
        for phone,cpu in targets(cpus):
            log=work/f'{mode}-{phone.name}-{cpu}.log'
            verify_frame(log.with_suffix('.png').read_bytes(),phone,composition)
            text=log.read_text(errors='replace')
            panel_base(text,phone)
            if root:
                verify_root_order(text)
                verify_root_pixels(log,phone)
            if visibility: verify_visibility(log,phone,text,root)
            marker='WINDOW owner submitted 2 IOSurface swaps'
            owner_start=text.find('REUSE second exited 57, restarting alone')
            need(text.count(marker)==1 and 0<=owner_start<text.find(marker) and
                 owner_start<text.find('MiniIOMobileFramebuffer: swap 1 layer'),
                 'Display ownership '+log.name)
            swaps=re.findall(r'^MiniIOMobileFramebuffer: swap (\d+) layer 0: surface (\d+) '
                             r"\(1125x2436 'BGRA'\) from 0,0 1125x2436 to 0,0 1125x2436, layers set 0xf$",
                             text,re.M)
            need(swaps==[(str(i+1),'1') for i in range(4 if root else 2)],'Window swaps '+log.name)
            total+=1
    print('PASS',total,'panels with two root and two visibility swaps each' if root else 'panel captures with two full-size swaps each')
