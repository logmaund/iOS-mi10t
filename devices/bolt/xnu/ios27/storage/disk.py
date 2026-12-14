"""Produce one regular local QEMU disk image. No device file arguments."""
from pathlib import Path
from uuid import UUID, uuid5, NAMESPACE_URL
import hashlib, os, shutil, struct, sys, tempfile, zlib
SECTOR=512
ALIGN=2048
TYPE=UUID('7c3457ef-0000-11aa-aa11-00306543ecac').bytes_le
PARTS=(
    ('iosroot','system',9472835584,'dd73872087a5c33366d96b2cd8c799917f1c81aff8e2bb8f03fd68453a05f0a0'),
    ('ioscache','cryptex-system',5498732544,'aed6e91c32dec9663dbec8870557e3dda11dd445c91dce8ef5d89f9a1a296d30'),
    ('iosapp','cryptex-app',16777216,'37f1a44e69120d0a1bab947bb4d69714e2e0dcfb9a8d75c13b71df336463a408'),
)
def guid(name):
    return uuid5(NAMESPACE_URL,'urn:bolt:24A446:'+name).bytes_le

def layout():
    start=ALIGN
    parts=[]
    for name,source,n,sha in PARTS:
        assert n%(SECTOR*ALIGN)==0
        end=start+n//SECTOR
        parts.append((name,source,start,end-1,sha))
        start=end
    return parts,start+ALIGN

def blocks(extra=None):
    parts,size=layout()
    kind=TYPE
    if extra:
        name,n,kind=extra
        if n<=0 or n%ALIGN: raise ValueError('Expected a positive aligned sector count')
        parts.append((name,None,size-ALIGN,size-ALIGN+n-1,None))
        size+=n
    entries=bytearray(128*128)
    for i,(name,source,a,b,_) in enumerate(parts):
        partition_type=kind if source is None else TYPE
        struct.pack_into('<16s16sQQQ72s',entries,128*i,partition_type,guid(name),a,b,1<<60,name.encode('utf-16le'))
    def header(h,alt,p):
        sector=bytearray(SECTOR)
        struct.pack_into('<8s4I4Q16sQ3I',sector,0,b'EFI PART',65536,92,0,0,h,alt,34,size-34,
                         guid('disk'),p,128,128,zlib.crc32(entries))
        struct.pack_into('<I',sector,16,zlib.crc32(sector[:92]))
        return sector
    mbr=bytearray(SECTOR)
    struct.pack_into('<B3sB3sII',mbr,446,0,b'\0\2\0',0xee,b'\xff'*3,1,size-1)
    mbr[510:]=b'\x55\xaa'
    return {0:mbr,1:header(1,size-1,2),2:entries,size-33:entries,size-1:header(size-1,1,size-33)}

def verify(path):
    parts,size=layout()
    if path.is_symlink() or not path.is_file() or path.stat().st_size!=size*SECTOR:
        raise ValueError('Expected a local 24A446 disk image')
    with path.open('rb') as f:
        for lba,expected in blocks().items():
            f.seek(lba*SECTOR)
            if f.read(len(expected))!=expected: raise ValueError('GPT mismatch')
        verify_payloads(f)
    return path

def verify_payloads(f):
    parts,_=layout()
    for name,_,a,b,sha in parts:
        f.seek(a*SECTOR)
        h=hashlib.sha256()
        remaining=(b+1-a)*SECTOR
        while remaining:
            buf=f.read(min(remaining,4*1024**2))
            if not buf: raise EOFError(name)
            h.update(buf)
            remaining-=len(buf)
        if h.hexdigest()!=sha: raise ValueError('Mismatched content '+name)
        print('PASS',name,a,b,flush=True)

def build(lab):
    os.umask(0o077)
    dst=lab/'storage-lab'
    dst.mkdir(exist_ok=True)
    target=dst/'ios27-readonly.img'
    if target.exists() or target.is_symlink(): return verify(target)
    parts,size=layout()
    if shutil.disk_usage(dst).free<size*SECTOR+8*1024**3:
        raise ValueError('Insufficient space to build the local image')
    with tempfile.TemporaryDirectory(dir=dst) as td:
        temp=Path(td)/'image'
        with temp.open('xb') as f:
            f.truncate(size*SECTOR)
            for lba,buf in blocks().items():
                f.seek(lba*SECTOR)
                f.write(buf)
            for name,source,a,b,sha in parts:
                path=lab/'ios-inputs/24A446/images'/(source+'.dmg')
                if not path.is_file() or path.is_symlink() or path.stat().st_size!=(b-a+1)*SECTOR:
                    raise ValueError(name)
                f.seek(a*SECTOR)
                with path.open('rb') as image: shutil.copyfileobj(image,f,4*1024**2)
                print('Prepared',name,flush=True)
            f.flush()
            os.fsync(f.fileno())
        verify(temp)
        temp.chmod(0o400)
        os.link(temp,target)
    return target

if __name__=='__main__':
    print(build(Path(sys.argv[1]).resolve()))
