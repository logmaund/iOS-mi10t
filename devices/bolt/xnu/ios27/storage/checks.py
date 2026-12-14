"""Check an existing QEMU USB run and exercise an incomplete volume set in a second VM."""
from pathlib import Path
import os, re, struct, subprocess, sys, tempfile, zlib
import disk
import run

def check_gpt(path,esp=False):
    # Parse both tables independently of disk.blocks().
    parts,sectors=disk.layout()
    if esp:
        parts.append(('BOLTQEMU',None,sectors-2048,sectors-2048+131072-1,None))
        sectors+=131072
    assert path.is_file() and not path.is_symlink() and path.stat().st_size==sectors*512
    with path.open('rb') as stream:
        def read(lba,n=512):
            stream.seek(lba*512)
            data=stream.read(n)
            assert len(data)==n
            return data
        mbr=read(0)
        assert mbr[510:]==b'\x55\xaa' and mbr[450]==0xee
        assert struct.unpack_from('<II',mbr,454)==(1,sectors-1)
        for current,other,table in [(1,sectors-1,2),(sectors-1,1,sectors-33)]:
            head=bytearray(read(current))
            assert head[:8]==b'EFI PART'
            length,crc=struct.unpack_from('<II',head,12)
            head[16:20]=bytes(4)
            assert length==92 and zlib.crc32(head[:length])==crc
            assert struct.unpack_from('<4Q',head,24)==(current,other,34,sectors-34)
            assert head[56:72]==disk.guid('disk')
            offset,count,entry_size,checksum=struct.unpack_from('<QIII',head,72)
            assert (offset,count,entry_size)==(table,128,128)
            entries=read(offset,count*entry_size)
            assert zlib.crc32(entries)==checksum and not any(entries[128*len(parts):])
            last=33
            for i,(name,_,start,end,_) in enumerate(parts):
                kind,uid,a,b,flags,label=struct.unpack_from('<16s16sQQQ72s',entries,128*i)
                expected=disk.TYPE if i<3 else bytes.fromhex('28732ac11ff8d211ba4b00a0c93ec93b')
                assert kind==expected and uid==disk.guid(name)
                assert last<a<=b<=sectors-34 and (a,b)==(start,end) and a%2048==0
                assert flags==(1<<60) and label.decode('utf-16le').rstrip('\0')==name
                last=b
    print('PASS protective MBR, both GPT headers, CRCs, partition identities and extents')

def check_logs(out,temp):
    run.verify(out/'usb.log')
    text=(out/'usb.log').read_text()
    for old,new in [('IOSVOL 3 read-only disks',''),('IOSVOL end',''),('its pages and its reads agree','reads DIFFER'),
                    (str(run.FNV64),'0'),('/cache: apfs from /dev/ufs_ioscache','/cache: invalid'),
                    ('Rave24A446.D52gOS','wrong volume')]:
        assert old in text
        altered=temp/'altered.log'
        altered.write_text(text.replace(old,new))
        try:
            run.verify(altered)
        except ValueError:
            continue
        raise AssertionError(old)
    print('PASS six rejected log mutations')

def check_refusal(lab,out,path,temp):
    # Sparse fixture contains just the GPT and two APFS superblocks, with no app volume.
    sample=temp/'incomplete.img'
    parts,sectors=disk.layout()
    with sample.open('xb') as f,path.open('rb') as src:
        f.truncate(sectors*512)
        for lba,data in disk.blocks().items():
            f.seek(lba*512)
            f.write(data)
        for _,_,start,_,_ in parts[:2]:
            src.seek(start*512)
            f.seek(start*512)
            f.write(src.read(4096))
        f.seek((sectors-1)*512)
        f.write(b'X')
    try:
        disk.verify(sample)
    except ValueError as err:
        assert str(err)=='GPT mismatch'
    else:
        raise AssertionError('Corrupt backup header accepted')
    with sample.open('r+b') as f:
        f.seek((sectors-1)*512)
        f.write(b'E')
    check_gpt(sample)
    assert not re.search(r'[,\s]',str(sample))
    log=out/'incomplete.log'
    image=out/'vm/standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
    assert (out/'vm/volumes.h').read_text().startswith('#define IOSVOL_LOGICAL 1\n'), 'Run with --usb first'
    extra=f'-drive file={sample},format=raw,if=none,id=media,readonly=on -device usb-storage,removable=on,drive=media'
    subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--cpus','2','--qemu',extra,
                    '--until','IOSVOL incomplete mask|IOSVOL 3 read-only disks','--after','2','--seconds','45',
                    '--log',log,image],cwd=lab,env=dict(os.environ,QEMU_MEMORY='3072M'),check=True,timeout=85)
    text=log.read_text(errors='replace')
    assert 'IOSVOL incomplete mask 3' in text and 'IOSVOL 3 read-only disks' not in text
    assert 'apfs from /dev/ufs_' not in text
    print('PASS rejected corrupt GPT then refused incomplete USB set in firmware')

if __name__=='__main__':
    if not __debug__: raise RuntimeError('Assertions required')
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    out=lab/'storage-lab'
    path=out/'ios27-readonly.img'
    check_gpt(path)
    with tempfile.TemporaryDirectory(dir=out) as name:
        check_logs(out,Path(name))
        check_refusal(lab,out,path,Path(name))
