"""Build the read-only FAT16 disk and Enter button. No flashing."""
import os,hashlib,subprocess,sys,shutil,struct
from pathlib import Path
from pyfatfs.PyFat import PyFat
from pyfatfs.PyFatFS import PyFatFS
if not __debug__: raise ValueError('Enable Python assertions')
lab=Path(sys.argv[1]).resolve()
here=Path(__file__).resolve().parent
fork=here.parents[2]
out=lab/'esp'
src=out/'src'
src.mkdir(parents=True,exist_ok=True)
os.chdir(out)
base=fork/'out/enter/esp32'
for header in ('enter_button.h','usb_keyboard.h','local_enter.h'):
    shutil.copy2(fork/'bridge'/header,src/header)
# This retains the physical button, read-only USB and serial history format.
s=(base/'src/main.cpp').read_text()
assert 'return false;' in s and 'drive.onWrite(denyWrite);' in s and 'local_enter::tick();' in s
(src/'main.cpp').write_text(s.replace('Razer EFI Diagnostic','Razer XNU RAM boot').replace('EFI Diagnostic','XNU RAM Boot'))
ini=(base/'platformio.ini').read_text().replace('framework = arduino','framework = arduino\nboard_build.partitions = xnu.csv\nboard_build.embed_files = volume.bin')
(out/'platformio.ini').write_text(ini)
(out/'xnu.csv').write_text('''nvs,data,nvs,0x9000,0x5000
otadata,data,ota,0xe000,0x2000
app0,app,ota_0,0x10000,0x660000
spiffs,data,spiffs,0x670000,0x180000
coredump,data,coredump,0x7f0000,0x10000
''')
app=(lab/'packed/bolt/EFI/BOOT/BOOTAA64.EFI').read_bytes()
path=out/'bolt.img'
path.write_bytes(b'')
fat=PyFat()
fat.mkfs(str(path),fat_type=16,size=16*1024*1024,label='BOLTXNU')
fat.close()
with PyFatFS(str(path)) as fs:
    fs.makedirs('EFI/BOOT')
    fs.writebytes('EFI/BOOT/BOOTAA64.EFI',app)
    fs.writebytes('README.TXT',b'Bolt XNU 12377 RAM boot. Razer Phone 2 only. BOOT is Enter.\r\n')
with PyFatFS(str(path),read_only=True) as fs:
    assert fs.readbytes('EFI/BOOT/BOOTAA64.EFI')==app
raw=path.read_bytes()
assert len(raw)==16777216 and raw.count(app)==1 and len(app)%512==0
first=raw.index(app)//512
assert raw.index(app)==first*512
last=first+len(app)//512-1
prefix=raw.rstrip(b'\0')
prefix=prefix.ljust((len(prefix)+511)&~511,b'\0')
(out/'volume.bin').write_bytes(prefix)
(src/'read.h').write_text('''#pragma once
#include <stdint.h>
#include <string.h>
constexpr uint32_t sectorCount=32768;
extern const unsigned char volume[] asm("_binary_volume_bin_start");
static int32_t readDisk(uint32_t lba,uint32_t offset,void *dst,uint32_t n){
    uint64_t pos=(uint64_t)lba*512+offset;
    if(pos+n>sectorCount*512ULL) return -1;
    const uint64_t used=VOLUME_BYTES;
    uint32_t take=pos>=used?0:(pos+n>used?used-pos:n);
    if(take) memcpy(dst,volume+pos,take);
    if(take<n) memset((uint8_t*)dst+take,0,n-take);
    return n;
}
'''.replace('VOLUME_BYTES',str(len(prefix))))
(src/'progress.h').write_text('''#pragma once
constexpr uint32_t configured=1u<<16, attemptedWrite=1u<<19;
static uint32_t observation(uint32_t lba,uint32_t offset,uint32_t n) {
    const uint64_t a=(uint64_t)lba*512+offset,b=a+n;
    uint32_t f=(1u<<17) | (a<512?1u<<18:0);
    // Sample 16 places across the EFI. Reads alone never establish XNU entry.
    for(unsigned i=0;i<16;i++) {
        uint64_t p=(FIRST+(LAST-FIRST)*i/15)*512ULL;
        if(a<=p && b>=p+512) f|=1u<<i;
    }
    return f;
}
'''.replace('FIRST',str(first)).replace('LAST',str(last)))
def run(*cmd,**kw):subprocess.run(cmd,check=True,**kw)
# Compile the USB read logic on the Mac and reconstruct the whole USB image.
(out/'check.cpp').write_text('''#include "src/read.h"
#include "src/progress.h"
#include <cassert>
#include <cstdio>
unsigned char backing[16777216] asm("_binary_volume_bin_start");
int main() {
    assert(fread(backing,1,sizeof(backing),stdin)==USED);
    uint8_t buf[4096];
    uint32_t mask=0;
    for(unsigned i=0;i<sectorCount;i+=8){
        assert(readDisk(i,0,buf,4096)==4096);
        mask|=observation(i,0,4096);
        assert(fwrite(buf,1,4096,stdout)==4096);
    }
    assert((mask&65535)==65535);
    assert(readDisk(sectorCount-1,510,buf,3)==-1);
    assert(readDisk(sectorCount,0,buf,1)==-1);
}
'''.replace('USED',str(len(prefix))))
run('/usr/bin/clang++','-std=c++17','check.cpp','-o','check')
with open('volume.bin','rb') as inp, open('readback.img','wb') as dst: run('./check',stdin=inp,stdout=dst)
assert (out/'readback.img').read_bytes()==raw
with open('build.log','w') as log:run(lab/'.venv/bin/pio','run','-e','observe',stdout=log,stderr=subprocess.STDOUT)
build=out/'.pio/build/observe'
fw=(build/'firmware.bin').read_bytes()
assert len(fw)<=0x660000 and fw.count(prefix)==1 and b'RazerLink' not in fw and b'BOOT_ENTER enabled=' in fw
assert (build/'bootloader.bin').read_bytes()==(base/'.pio/build/observe/bootloader.bin').read_bytes()
for p in [path,build/'partitions.bin',build/'firmware.bin']:
    print(p.name,p.stat().st_size,hashlib.sha256(p.read_bytes()).hexdigest())
