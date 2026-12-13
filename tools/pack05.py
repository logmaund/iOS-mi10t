"""Stage the existing ESP32 disk project in an isolated output. No upload."""
import hashlib, shutil, subprocess, sys
from struct import pack
from pathlib import Path

root=Path(__file__).resolve().parents[1]
esp=root.parent/'razer/esp32'
out=root/'out/test05'
stage=out/'esp32'
app=out/'test05.efi'
if not __debug__: raise RuntimeError('Enable Python assertions')
assert 0<app.stat().st_size<=23*512 and app.stat().st_size%512==0
(stage/'src').mkdir(parents=True,exist_ok=True)
for name in ('src/main.cpp','src/progress.h','src/read.h','test_read.cpp','test_progress.cpp',
             'platformio.ini','make_disk.py','embed.py'):
    shutil.copy2(esp/name,stage/name)
(stage/'selected.py').write_text("""from pathlib import Path
root = Path(__file__).resolve().parent
app = root.parent/'test05.efi'
""")
script=stage/'make_disk.py'
s=script.read_text()
s=s[:s.index('    note =')]+"""    note = b'Razer Phone 2 Display Test 05. Simulated GPU failures. Read-only result cards.'
"""+s[s.index("    fs.writebytes('README.TXT'"):]
s=s.replace('    fs.makedirs(\'EFI/BOOT\')',"""    fs.makedirs('EFI/BOOT')
    fs.writebytes('LICENSE.TXT',Path('../GopFramebuffer-LICENSE').read_bytes())""")
# Widely separated result cards avoid treating a single sequential read as a result.
s=s.replace("    fs.writebytes('README.TXT'", """    fs.writebytes('PAD1.BIN',bytes(256*1024))
    fs.writebytes('PASS05.TXT',b'PASS05.TXT Frame readback passed'.ljust(512))
    fs.writebytes('PAD2.BIN',bytes(256*1024))
    fs.writebytes('STOP05.TXT',b'STOP05.TXT Check the display for the reason'.ljust(512))
    fs.writebytes('README.TXT'""")
script.write_text(s)

def run(*args,**kw):
    subprocess.run(args,cwd=stage,check=True,**kw)

run(sys.executable,'make_disk.py')
run(sys.executable,'embed.py')
image=(stage/'diagnostic.img').read_bytes()
locations=[]
for marker in (b'PASS05.TXT Frame',b'STOP05.TXT Check'):
    at=image.index(marker)
    assert at%512==0 and image.count(marker)==1
    locations.append(at//512)
assert locations[1]-locations[0]>256
progress=stage/'src/progress.h'
s=progress.read_text().replace('<= 25','<= 23')
s=s.replace('    return flags;',f'''    if(first<={locations[0]}ULL*512 && end>=({locations[0]}ULL+1)*512) flags|=1u<<30;
    if(first<={locations[1]}ULL*512 && end>=({locations[1]}ULL+1)*512) flags|=1u<<31;
    return flags;''')
progress.write_text(s)
test=stage/'test_progress.cpp'
s=test.read_text().rstrip()
test.write_text(s[:-1]+f'''    assert(observation({locations[0]},0,512)==(anyRead|(1u<<30)));
    assert(observation({locations[1]},0,512)==(anyRead|(1u<<31)));
    assert(observation({locations[0]},0,511)==anyRead);
    assert(observation({locations[0]},0,{locations[1]-locations[0]+1}*512)==(anyRead|(3u<<30)));
}}\n''')
print('Result sectors',locations)
for test in ('test_progress','test_read'):
    run('clang++','-std=c++17',test+'.cpp','-o',test)
run('./test_progress')
disk=stage/'reconstructed.img'
with disk.open('wb') as output:
    run('./test_read',stdout=output)
raw=disk.read_bytes()
assert raw==(stage/'diagnostic.img').read_bytes() and raw.count(app.read_bytes())==1
assert b'Display Test 05' in raw and (out/'GopFramebuffer-LICENSE').read_bytes() in raw
with (stage/'build.log').open('w') as log:
    run(esp/'.venv/bin/pio','run','-e','observe',stdout=log,stderr=subprocess.STDOUT)
firmware=stage/'.pio/build/observe/firmware.bin'
blocks=b''.join(pack('<I',i//512)+raw[i:i+512] for i in range(0,len(raw),512) if any(raw[i:i+512]))
assert firmware.read_bytes().count(blocks)==1
for name in ('partitions.bin','bootloader.bin'):
    assert (firmware.parent/name).read_bytes()==(esp/'handoff03/.pio/build/observe'/name).read_bytes()
manifest=''.join(f'{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.relative_to(out)}\n'
                 for f in (app,disk,firmware))
(out/'SHA256SUMS').write_text(manifest)
print(manifest)
