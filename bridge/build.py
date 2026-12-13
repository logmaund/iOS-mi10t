"""Build locally from the already tested Test 05 disk. No serial or phone access."""
from pathlib import Path
import argparse, hashlib, os, shutil, struct, subprocess

if not __debug__: raise RuntimeError('Enable Python assertions')
here=Path(__file__).resolve().parent
root=here.parent
base=root/'out/test05/esp32'
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--enter-only',action='store_true',help='Local BOOT button, no Bluetooth')
local=parser.parse_args().enter_only
out=root/'out'/('enter' if local else 'bridge')
stage=out/'esp32'
os.umask(0o077)
(stage/'src').mkdir(exist_ok=True,parents=True)
out.chmod(0o700)
source=base/'src/main.cpp'
disk=(base/'reconstructed.img').read_bytes()
assert hashlib.sha256(disk).hexdigest()=='e6c81fb28f7c268030f52d8ab6931da9b6d75146cdaa99e96a13b81331e81231'
for path in ('platformio.ini','src/disk.h','src/extent.h','src/progress.h','src/read.h','test_read.cpp','test_progress.cpp'):
    shutil.copy2(base/path,stage/path)
headers=('local_enter.h','enter_button.h') if local else ('bridge.h','menu.h')
for path in ('usb_keyboard.h',*headers):
    shutil.copy2(here/path,stage/'src'/path)
if local:
    subprocess.run(['clang++','-std=c++17',here/'check_enter.cpp','-o',out/'check_enter'],check=True)
    subprocess.run([out/'check_enter'],check=True)
else:
    key=out/'menu.key'
    if not key.exists():
        with key.open('xb') as f: f.write(os.urandom(32))
    assert not key.is_symlink() and key.stat().st_mode & 0o077 == 0 and key.stat().st_size==32
    (stage/'src/pairing.h').write_text('static const uint8_t localKey[]={'+','.join(map(str,key.read_bytes()))+'};\n')
s=source.read_text()
init='local_enter::begin();' if local else 'menu::setupMenu();'
start='' if local else '    menu::radio(history.entries[0].id);\n'
tick='local_enter::tick();' if local else 'menu::serviceMenu();'
for before,after in [
    ('void setup() {',f'#include "{headers[0]}"\nvoid setup() {{'),
    ('    USB.productName',f'    {init}\n    USB.productName'),
    ('}\nvoid loop() {',start+'}\nvoid loop() {\n    '+tick),
    ('ticks++%10==','ticks++%200==' if local else 'ticks++%100=='),
    ('delay(100);','delay(5);' if local else 'delay(10);')]:
    assert s.count(before)==1
    s=s.replace(before,after)
(stage/'src/main.cpp').write_text(s)
def run(*args,**kw):
    subprocess.run(args,cwd=stage,check=True,**kw)
for test in ('test_progress','test_read'):
    run('clang++','-std=c++17',test+'.cpp','-o',test)
run('./test_progress')
with (stage/'reconstructed.img').open('wb') as f: run('./test_read',stdout=f)
assert disk==(stage/'reconstructed.img').read_bytes()
with (out/'build.log').open('w') as log:
    run(root.parent/'razer/esp32/.venv/bin/pio','run','-e','observe',stdout=log,stderr=subprocess.STDOUT)
build=Path('.pio/build/observe')
for name in ('partitions.bin','bootloader.bin'):
    assert (stage/build/name).read_bytes()==(base/build/name).read_bytes()
app=(stage/build/'firmware.bin').read_bytes()
blocks=b''.join(struct.pack('<I',i//512)+disk[i:i+512] for i in range(0,len(disk),512) if any(disk[i:i+512]))
assert app.count(blocks)==1
if local:
    assert b'BOOT_ENTER enabled=' in app and b'RazerLink' not in app
    assert b'BLEDevice' not in (stage/build/'firmware.elf').read_bytes()
else:
    assert app.count(key.read_bytes())==1
digest=hashlib.sha256(app).hexdigest()
(out/'SHA256SUMS').write_text(digest+'  esp32/.pio/build/observe/firmware.bin\n')
print('Verified disk, progress flags, partition layout, bootloader and embedded data.',digest)
