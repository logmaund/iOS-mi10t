"""Local Razer boot_b candidate. No device access or partition writes."""
import gzip
from hashlib import sha1, sha256
import lzma
from pathlib import Path
import struct
import sys
from uuid import UUID
import zlib

BASE = '2e563fd438689af2614670f0be208904a9294129fb090a53be9a2408a8282312'
PAYLOAD = '01572db0508415f194d5ee8ddbf51eb15b58a24120f7e7bfbc132ec00c02e8b2'
APP = UUID('c127a61a-d0cc-4b56-a727-52c3f206304f').bytes_le
UAS = UUID('2a24787e-e09c-43ce-b5cf-d03066f6092f').bytes_le
BDS = UUID('6d33944a-ec75-4855-a54d-809c75241f6c').bytes_le
OLD = 'USB Attached SCSI (UAS) Storage'.encode('utf-16le')
NEW = 'Darwin XNU - Razer RAM boot'.encode('utf-16le').ljust(len(OLD),b'\0')
FVOFF = 0x10ea0
PAGE = 2048
SLOT = 64 << 20


def require(ok, label):
    if not ok:
        raise ValueError(label)


def size(b):
    return int.from_bytes(b,'little')


def align(n,unit):
    return (n+unit-1)//unit*unit


def u32(n):
    return struct.pack('<I',n)


def header_sum(fv):
    return sum(struct.unpack_from('<36H',fv)) & 65535


def records(fv):
    require(fv[40:44]==b'_FVH' and fv[48:50]==b'H\0' and not header_sum(fv),'FV header')
    require(len(fv)==size(fv[32:40])==size(fv[56:60])*size(fv[60:64]),'FV size')
    pos = 72
    files = {}
    while pos+24<=len(fv) and fv[pos:pos+24]!=b'\xff'*24:
        h = fv[pos:pos+24]
        n = size(h[20:23])
        require(24<=n<0xffffff and pos+n<=len(fv),'FFS size')
        require(h[17]==170 and h[23]==248 and not (h[19]&0x41),'FFS attributes')
        require((sum(h[:17])+sum(h[18:23]))%256==0,'FFS header checksum')
        require(h[:16] not in files,'duplicate GUID')
        files[h[:16]] = (pos, fv[pos:pos+n])
        pos += align(n,8)
    require(fv[pos:]==b'\xff'*(len(fv)-pos),'unexpected FV tail')
    return files,pos


def ffs_header(old,n):
    require(24<=n<0xffffff,'FFS length')
    h = bytearray(old[:24])
    h[20:23] = n.to_bytes(3,'little')
    h[16] = (-sum(h[:16])-sum(h[18:23])) & 255
    return bytes(h)


def section(kind,data):
    return (len(data)+4).to_bytes(3,'little')+bytes([kind])+data


def extend(inner,app):
    files,pos = records(inner)
    require(APP not in inner and UAS in files and BDS in files,'unexpected application layout')
    offset,bds = files[BDS]
    # Only change the registered menu item. The actual UAS application and
    # Simple Init's own GUID reference remain present in their original files.
    require(bds.count(UAS)==bds.count(OLD)==1 and bds[19]==0,'menu metadata')
    changed = bds.replace(UAS,APP).replace(OLD,NEW)
    fv = bytearray(inner[:pos])
    fv[offset:offset+len(bds)] = changed
    body = section(0x10,app)+section(0x15,'BoltDarwin\0'.encode('utf-16le'))
    fv += ffs_header(APP+b'\0\xaa\x09\0\0\0\0\xf8',24+len(body))+body
    fv += b'\xff'*(align(len(fv),64)-len(fv))
    fv[32:40] = struct.pack('<Q',len(fv))
    fv[56:60] = u32(len(fv)//64)
    fv[50:52] = b'\0\0'
    fv[50:52] = struct.pack('<H',-header_sum(fv)&65535)
    return bytes(fv)


def unpack(image):
    require(len(image)<=SLOT and image[:8]==b'ANDROID!' and image[36:44]==u32(PAGE)+u32(1),'boot header')
    require(image[16:20]==u32(1) and image[24:28]==image[1632:1636]==u32(0),'boot components')
    n = size(image[8:12])
    kernel = image[PAGE:PAGE+n]
    require(image[PAGE+n:]==bytes(align(n,PAGE)-n)+b'\n'+bytes(PAGE-1),'Android padding')
    require(sha1(kernel+u32(n)+b'\n'+u32(1)+bytes(8)).digest()==image[576:596],'boot ID')
    dec = zlib.decompressobj(31)
    raw = dec.decompress(kernel,0x2000081)
    require(dec.eof and len(raw)==0x2000080 and dec.unused_data[:4]==bytes.fromhex('d00dfeed'),'wrapper')
    outer = raw[128:]
    files,_ = records(outer)
    p,f = files[UUID('9e21fd93-9c72-4c15-8c4b-e77f1db2d792').bytes_le]
    require(p==FVOFF and f[18]==11 and f[27]==2 and size(f[24:27])==len(f)-24,'FV image file')
    require(f[28:44]==UUID('ee4e5898-3914-4259-9d6e-dc7bd79403cf').bytes_le
            and f[44:48]==b'\x18\0\x01\0','guided LZMA')
    require(size(f[53:61])<48<<20,'unpacked size limit')
    plain = lzma.decompress(f[48:],format=lzma.FORMAT_ALONE,memlimit=64<<20)
    require(plain[:4]==bytes.fromhex('ffffff17') and len(plain)==size(plain[4:8])==size(f[53:61]),'FV section')
    records(plain[8:])
    return raw,dec.unused_data,plain[8:]


def pack(base,app):
    require(sha256(base).hexdigest()==BASE and sha256(app).hexdigest()==PAYLOAD,'input pin')
    raw,dtb,inner = unpack(base)
    fv = extend(inner,app)
    plain = bytes.fromhex('ffffff17')+u32(len(fv)+8)+fv
    stream = lzma.compress(plain,format=lzma.FORMAT_ALONE,preset=7)
    stream = stream[:5]+struct.pack('<Q',len(plain))+stream[13:]
    offset = 128+FVOFF
    original = raw[offset:offset+48]
    require(stream[:5]==raw[offset+48:offset+53],'LZMA settings')
    file = ffs_header(original,48+len(stream)) + section(2,original[28:48]+stream)
    require(offset+len(file)<=len(raw),'fixed FD overflow')
    out = (raw[:offset]+file).ljust(len(raw),b'\xff')
    kernel = gzip.compress(out,compresslevel=9,mtime=0)+dtb
    header = bytearray(base[:PAGE])
    header[8:12] = u32(len(kernel))
    header[576:596] = sha1(kernel+u32(len(kernel))+b'\n'+u32(1)+bytes(8)).digest()
    return bytes(header)+kernel.ljust(align(len(kernel),PAGE),b'\0')+base[-PAGE:]


def verify(base,candidate,app):
    require(sha256(base).hexdigest()==BASE and sha256(app).hexdigest()==PAYLOAD,'input pin')
    raw,tree,inner = unpack(base)
    new,dtb,fv = unpack(candidate)
    require(base[:8]+base[12:576]+base[596:PAGE]==candidate[:8]+candidate[12:576]+candidate[596:PAGE],'boot parameters')
    require(raw[:128+FVOFF]==new[:128+FVOFF] and tree==dtb,'pre-PI firmware or DTB changed')
    old,_ = records(inner)
    result,_ = records(fv)
    require(result.keys()==old.keys()|{APP},'FV contents')
    for guid,(pos,data) in old.items():
        expected = data.replace(UAS,APP).replace(OLD,NEW) if guid==BDS else data
        require(result[guid]==(pos,expected),'original file or offset changed')
    record = result[APP][1]
    require(record[18]==9 and record[27]==16 and record[24+size(record[24:27]):]==
            section(0x15,'BoltDarwin\0'.encode('utf-16le')),'application sections')
    extracted = record[28:24+size(record[24:27])]
    require(extracted==app and extracted[:2]==b'MZ','EFI readback')
    return extracted


if __name__=='__main__':
    lab,source = map(Path,sys.argv[1:])
    out = lab/'internal'
    out.mkdir(mode=0o700,exist_ok=True)
    base = source.read_bytes()
    app = (lab/'known-good/bolt-01/BOOTAA64.EFI').read_bytes()
    image = pack(base,app)
    extracted = verify(base,image,app)
    (out/'bolt-b.img').write_bytes(image)
    (out/'renegade-original.img').write_bytes(base)
    (out/'extracted.efi').write_bytes(extracted)
    print('PASS',len(image),'of',SLOT,'bytes, SHA256',sha256(image).hexdigest(),flush=True)
