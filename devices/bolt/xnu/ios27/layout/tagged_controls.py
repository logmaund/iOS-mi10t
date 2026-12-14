"""Host-only tests of split pointer encodings and cache metadata checks."""
from pathlib import Path
import json,random,struct,subprocess,tempfile
from cache_classes import scan,class_list,OBJC
from inventory import audit


def vectors():
    rng=random.Random(24_446)
    order=(4,6,0,3,1,2,5)
    for tag in range(264):
        if tag==7: continue
        width=60 if tag<7 else 52
        limit=2**width
        slot=order[tag] if tag<7 else 7+(tag-8)*2**55
        for payload in [0,1,limit//2-1,limit//2,limit-1]+[rng.randrange(limit) for _ in range(32)]:
            bits=2**63+slot+8*payload
            if tag<136: bits^=0x25b354cc3717fa80
            signed=payload if payload<limit//2 else payload-limit
            yield struct.pack('<QQQq',tag,payload,bits,signed)


def check_cache(lab,springboard):
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    low=cache.maps[0][0]
    def target(word): return low+(word&0x3ffffffff)
    first=target(next(class_list(cache,OBJC))[0])
    obj=cache.read(first,40)
    ro=target(struct.unpack_from('<Q',obj,32)[0])&~7
    label=target(struct.unpack_from('<Q',cache.read(ro,32),24)[0])
    read=cache.read
    for addr,offset,replacement,expected in (
            (first,0,bytes(8),'Unaligned class'),
            (ro,0,struct.pack('<I',1),'Invalid class layout'),
            (ro,8,struct.pack('<I',1048577),'Invalid class layout'),
            (ro,24,bytes(8),'Metaclass name mismatch'),
            (label,0,b'X'*128,'Invalid or repeated class name')):
        def changed(pos,n):
            data=read(pos,n)
            if pos!=addr: return data
            return data[:offset]+replacement+data[offset+len(replacement):]
        cache.read=changed
        try: scan(cache,springboard)
        except ValueError as e:
            if str(e)!=expected: raise
        else: raise AssertionError('Altered class record accepted')


def verify_tags(lab,work,report):
    check_cache(lab,report['roots'][0])
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        binary=Path(tmp)/'tagged'
        subprocess.run(['/usr/bin/clang','-O2','-Wall','-Werror','-Wno-unused-function',
                        Path(__file__).with_name('tagged_controls.c'),'-o',binary],check=True)
        subprocess.run([binary],input=b''.join(vectors()),check=True)
    print('PASS 9731 tagged pointer vectors, 5 altered class records rejected')
