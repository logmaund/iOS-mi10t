"""Use the exact display routines from the pinned source for host and EFI checks."""
from check import ROOT, SOURCE, sources, checked, run, config
import os, shutil, subprocess
OUT=ROOT/'out/test05'
SRC=ROOT/'devices/shared/test05'
DISPLAY=SOURCE/'GopFramebuffer-apollo'

def extract(source,signature):
    start=source.index(signature)
    pos=source.index('{',start)+1
    depth=1
    while depth:
        depth+=(source[pos]=='{')-(source[pos]=='}')
        pos+=1
    return source[start:pos].replace(' override','')

def prepare():
    sources()
    OUT.mkdir(exist_ok=True,parents=True)
    source=(DISPLAY/'NativeLegacyDisplay.cpp').read_text()
    for output,methods in [('conversion',['static uint8_t *halfTable()', 'static bool convertHalfRows(']),
                           ('recovery',['    void kickSwapQueue()', '    void finishGpuSwap(int status)'])]:
        (OUT/(output+'.inc')).write_text('\n'.join(extract(source,m) for m in methods)+'\n')
    shutil.copy2(DISPLAY/'LICENSE',OUT/'GopFramebuffer-LICENSE')
    return ['clang++','-std=c++17','-Wall','-Wextra','-Werror','-I',OUT,'-I',DISPLAY,SRC/'recovery.cpp']

def host(flags):
    run(*flags,'-DHOST','-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-o',OUT/'host')
    logs=[]
    for target in ('apollo','bolt'):
        board=config(ROOT/'devices'/target/'profile.toml')
        width,height=board['display']
        pitch=width+8
        stride=board.get('stride_pixels',width+8)
        for mode in (1,2):
            result=subprocess.check_output([OUT/'host',*map(str,(width,height,pitch,stride,mode))],
                env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),text=True)
            logs.append(result)
            print(result,end='',flush=True)
    (OUT/'host.log').write_text(''.join(logs))

if __name__=='__main__':
    flags=prepare()
    host(flags)
    run(*flags,'-fno-exceptions','-fno-rtti','-ffreestanding','-fno-stack-protector',
        '--target=aarch64-pc-windows-msvc','-Oz','-c','-o',OUT/'display.obj')
    run('zig','build-exe',SRC/'main.zig',OUT/'display.obj','-target','aarch64-uefi',
        '-O','ReleaseSmall','-femit-bin='+str(OUT/'test05.efi'))
    print('EFI bytes', (OUT/'test05.efi').stat().st_size)
