"""Build the Bolt-only Test 04 from the pinned export. No device access."""
import os, re, struct, sys, shutil
from check import ROOT, CORE, sources, run, abi, profile, decode, checked

OUT = ROOT/'out/test04'
SRC = ROOT/'devices/bolt/test04'
DRIVER = CORE/'drivers/DarwinBoot/DarwinBootPkg/Driver'


def sparse_tree():
    from unixnu.devicetree import generate
    blob=bytearray(generate(OUT/'bolt.dtb',{}))
    checked(len(blob)<=12288,'ADT overflows staged pages')
    offsets={}
    for name,n in [('dram-base',8),('dram-size',8),('random-seed',256)]:
        key=struct.pack('<32sI',name.encode(),n)
        checked(blob.count(key)==1,'Ambiguous property')
        pos=blob.index(key)+len(key)
        offsets[name]=pos
        # Never present a build-time seed as fresh entropy. No consumer boots here.
        blob[pos:pos+n]=bytes(n)
    checked(decode(blob)['/chosen']['dram-base']==bytes(8),'Wrong offset')
    (OUT/'template.adt').write_bytes(blob)
    runs=bytearray()
    pos=0
    for gap in re.finditer(b'\x00{5,}',blob):
        while pos<gap.start():
            n=min(255,gap.start()-pos)
            runs+=struct.pack('<HB',pos,n)+blob[pos:pos+n]
            pos+=n
        pos=gap.end()
    while pos<len(blob):
        n=min(255,len(blob)-pos)
        runs+=struct.pack('<HB',pos,n)+blob[pos:pos+n]
        pos+=n
    runs+=struct.pack('<HB',len(blob),0)
    (OUT/'tree.inc').write_text(f"""#define BASE_OFFSET {offsets['dram-base']}u
#define SIZE_OFFSET {offsets['dram-size']}u
#define TREE_BYTES {len(blob)}u
static const unsigned char runs[] = {{{','.join(map(str,runs))}}};
""")
    print('ADT bytes',len(blob),'packed',len(runs))


def build():
    sources()
    sys.path.insert(0,str(CORE/'scripts'))
    OUT.mkdir(parents=True,exist_ok=True)
    abi(OUT)
    profile('bolt',OUT)
    sparse_tree()
    code=(DRIVER/'DarwinBoot.c').read_text()
    types=code[code.index('#define MAX_SEGMENTS'):code.index('STATIC EFI_HANDLE  mImage;')]
    start=code.index('STATIC\nVOID\nPlaceImage (')
    (OUT/'place.inc').write_text(types+code[start:code.index('\n}',start)+2]+'\n')
    shutil.copy2(DRIVER.parents[1]/'LICENSE',OUT/'DarwinBoot-LICENSE')
    flags=['-std=c11','-Wall','-Wextra','-Werror','-I',OUT,'-I',DRIVER,SRC/'bridge.c']
    run('clang',*flags,'-DTEST_HOST','-fsanitize=address,undefined','-o',OUT/'host')
    run(OUT/'host',env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
    run('clang','--target=aarch64-pc-windows-msvc','-ffreestanding','-fno-stack-protector',
        '-Oz','-c',*flags,'-o',OUT/'bridge.obj')
    run('zig','build-exe',SRC/'main.zig',OUT/'bridge.obj','-target','aarch64-uefi',
        '-O','ReleaseSmall','-femit-bin='+str(OUT/'test04.efi'))
    print('EFI size', (OUT/'test04.efi').stat().st_size)


if __name__=='__main__':
    build()
