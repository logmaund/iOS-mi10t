"""Stage the existing ESP32 disk project in an isolated output. No upload."""
import hashlib, shutil, subprocess, sys
from struct import pack
from pathlib import Path

root=Path(__file__).resolve().parents[1]
esp=root.parent/'razer/esp32'
out=root/'out/test04'
stage=out/'esp32'
app=out/'test04.efi'
if not __debug__: raise RuntimeError('Enable Python assertions')
assert 0<app.stat().st_size<=25*512 and app.stat().st_size%512==0
(stage/'src').mkdir(parents=True,exist_ok=True)
for name in ('src/main.cpp','src/progress.h','src/read.h','test_read.cpp','test_progress.cpp',
             'platformio.ini','make_disk.py','embed.py'):
    shutil.copy2(esp/name,stage/name)
(stage/'selected.py').write_text("""from pathlib import Path
root = Path(__file__).resolve().parent
app = root.parent/'test04.efi'
""")
script=stage/'make_disk.py'
s=script.read_text()
s=s[:s.index('    note =')]+"""    note = b'Razer Phone 2 UniXNU rehearsal 04. No kernel. Temporary 256 MiB allocation.'
"""+s[s.index("    fs.writebytes('README.TXT'"):]
s=s.replace('    fs.makedirs(\'EFI/BOOT\')',"""    fs.makedirs('EFI/BOOT')
    fs.writebytes('LICENSE.TXT',Path('../DarwinBoot-LICENSE').read_bytes())""")
script.write_text(s)

def run(*args,**kw):
    subprocess.run(args,cwd=stage,check=True,**kw)

run(sys.executable,'make_disk.py')
run(sys.executable,'embed.py')
for test in ('test_progress','test_read'):
    run('clang++','-std=c++17',test+'.cpp','-o',test)
run('./test_progress')
disk=stage/'reconstructed.img'
with disk.open('wb') as output:
    run('./test_read',stdout=output)
raw=disk.read_bytes()
assert raw==(stage/'diagnostic.img').read_bytes() and raw.count(app.read_bytes())==1
assert b'UniXNU rehearsal 04' in raw and (out/'DarwinBoot-LICENSE').read_bytes() in raw
with (stage/'build.log').open('w') as log:
    run(esp/'.venv/bin/pio','run','-e','observe',stdout=log,stderr=subprocess.STDOUT)
firmware=stage/'.pio/build/observe/firmware.bin'
blocks=b''.join(pack('<I',i//512)+raw[i:i+512] for i in range(0,len(raw),512) if any(raw[i:i+512]))
assert firmware.read_bytes().count(blocks)==1
for name in ('partitions.bin','bootloader.bin'):
    assert (firmware.parent/name).read_bytes()==(esp/'handoff03/.pio/build/observe'/name).read_bytes()
manifest=''.join(f'{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.relative_to(out)}\n'
                 for f in (app,out/'template.adt',disk,firmware))
(out/'SHA256SUMS').write_text(manifest)
print(manifest)
