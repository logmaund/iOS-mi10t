"""Create a single emulator-only boot and data stick, as a regular file on the Mac."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import uuid

from pyfatfs.PyFat import PyFat
from pyfatfs.PyFatFS import PyFatFS
import disk
from checks import check_gpt
import run
from run import sub

ESP=('BOLTQEMU',131072,uuid.UUID('c12a7328-f81f-11d2-ba4b-00a0c93ec93b').bytes_le)
BOOT='EFI/BOOT/BOOTAA64.EFI'
TABLE=disk.blocks(ESP)
SECTORS=max(TABLE)+1
OFFSET=(disk.layout()[1]-disk.ALIGN)*512

def firmware(header,script):
    rows=[]
    for index in range(4):
        entry=TABLE[2][128*index:128*(index+1)]
        node=struct.pack('<IQQ',index+1,*_extent(entry))+entry[16:32]
        rows.append('{'+','.join(map(str,node))+'}')
    signature='static const uint8_t ios_expected[4][36]={'+','.join(rows)+'};\n'
    prefix=signature+Path(__file__).with_name('source.h').read_text()
    header=sub(header,'    unsigned seen=0;', '''    unsigned seen=0;
    if(!ios_source()) { print("IOSUSB invalid boot source\\n"); return; }''')
    header=sub(header,'if(bio->media->last_block!=allowed[j].bytes/bs-1) continue;',
               '''if(bs!=512 || bio->media->last_block!=allowed[j].bytes/bs-1 ||
               !ios_same_usb(handles[i],j)) continue;''')
    header=sub(header,'            block_bios[block_shared.parts++]=bio;',
               '''            ios_media_id[block_shared.parts]=bio->media->media_id;
            block_bios[block_shared.parts++]=bio;''')
    # Once the three handles are selected, refuse changed or removed media on each request.
    script=sub(script,'ufs.write_text(s)',r'''guard='if (part < block_parts_kept && block_part_kept[part].block_size != 0'
assert s.count(guard)==1
s=s.replace(guard,"""if (op == BLOCK_OP_READ && part < 3 && part < block_parts_kept &&
        block_bios[part]->media && block_bios[part]->media->present &&
        block_bios[part]->media->read_only && block_bios[part]->media->block_size==512 &&
        block_bios[part]->media->media_id==ios_media_id[part] &&
        block_bios[part]->media->last_block==block_part_kept[part].blocks-1 &&
        block_part_kept[part].block_size != 0""")
ufs.write_text(s)
handoff=out/'src/run.c'
code=handoff.read_text()
line='\t\tblock_start();'
assert code.count(line)==1
code=code.replace(line,r"""
        if (this_mpidr!=0 || kernel_mpidr==this_mpidr ||
            psci_call(PSCI_AFFINITY_INFO,kernel_mpidr,0,0)!=1) {
            print("IOSUSB no idle second core\n");
            return 0;
        }
        print("IOSUSB second core available\n");
        block_start();
        if (!block_enabled || block_parts_kept!=3) {
            print("IOSUSB refusing handoff\n");
            return 0;
        }
""")
handoff.write_text(code)''')
    return prefix+header,script

def proxy_firmware(header,script):
    header,script=firmware(header,script)
    header=sub(header,' || !bio->media->read_only ||',' ||')
    header=sub(header,'block_bios[block_shared.parts++]=bio;',
               'block_bios[block_shared.parts++]=ios_reader_for(bio,j);')
    return '#define IOSUSB_PROXY 1\n'+header,script

def _extent(entry):
    first,last=struct.unpack_from('<QQ',entry,32)
    return first,last-first+1

def make_fat(path,efi):
    path.touch(exist_ok=False)
    fat=PyFat()
    fat.mkfs(str(path),fat_type=32,size=ESP[1]*512,label=ESP[0])
    fat.close()
    with PyFatFS(str(path)) as fs:
        fs.makedirs('EFI/BOOT')
        fs.writebytes(BOOT,efi.read_bytes())
    with PyFatFS(str(path),read_only=True) as fs:
        if fs.readbytes(BOOT)!=efi.read_bytes(): raise ValueError('EFI readback failed')
    if path.stat().st_size!=ESP[1]*512: raise ValueError('EFI partition size')

def prepare(lab):
    out=lab/'storage-lab'
    original=out/'ios27-readonly.img'
    source=disk.verify(original)
    efi=run.build(lab,True,stick=firmware)
    if shutil.disk_usage(out).free<SECTORS*512+8*1024**3: raise ValueError('Low disk space')
    target=out/'qemu-usb-boot.img'
    if target.is_symlink() or (target.exists() and not target.is_file()): raise ValueError(target)
    with tempfile.TemporaryDirectory(dir=out) as td:
        fat=Path(td)/'boot.fat'
        make_fat(fat,efi)
        image=Path(td)/'stick.img'
        # macOS APFS copy-on-write clone keeps the data payloads shared locally.
        subprocess.run(['/bin/cp','-c',source,image],check=True)
        if image.samefile(source): raise ValueError('Clone isolation failure')
        image.chmod(0o600)
        with image.open('r+b') as f:
            f.truncate(SECTORS*512)
            f.seek(OFFSET)
            with fat.open('rb') as boot:
                shutil.copyfileobj(boot,f,1024**2)
            for sector,data in TABLE.items():
                f.seek(sector*512)
                f.write(data)
            f.flush()
            os.fsync(f.fileno())
            for sector,data in TABLE.items():
                f.seek(sector*512)
                if f.read(len(data))!=data: raise ValueError('GPT verification')
            f.seek(OFFSET)
            if f.read(fat.stat().st_size)!=fat.read_bytes(): raise ValueError('EFI extent')
        check_gpt(image,esp=True)
        with image.open('rb') as f:
            disk.verify_payloads(f)
        image.chmod(0o400)
        image.replace(target)
    print('PASS single USB image',target,target.stat().st_size,'bytes')
    return target

if __name__=='__main__':
    os.umask(0o077)
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('lab',type=Path)
    prepare(ap.parse_args().lab.resolve())
