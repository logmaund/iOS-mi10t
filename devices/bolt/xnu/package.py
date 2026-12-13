"""Make separate Bolt and QEMU removable-media loaders. No device access."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys, zlib

here=Path(__file__).resolve().parent
lab=Path(sys.argv[1]).resolve()
repo=lab/'hakios'
src=repo/'arch/arm64/boot'
out=lab/'standalone'
out.mkdir(exist_ok=True)
os.environ.update(HAKIOS_DEVICES=str(here/'boards'),KCONFIG_FRAGMENTS='qemu')
def run(*args):
    subprocess.run(args,cwd=out,check=True)
if not __debug__: raise ValueError('Assertions required')
assert subprocess.check_output(['git','-C',repo,'rev-parse','HEAD'],text=True).strip()=='f6255b626910bede2f147b91f763af359119fd9f'
run(repo/'tools/gen_headers.py','--out',out)
for h in ('identity.h','efi.h'):
    shutil.copyfile(src/h,out/h)
shutil.copytree(src/'src',out/'src',dirs_exist_ok=True)
loader=(src/'loader.c').read_text().split('#include "src/usb.c"')[0]
# Do not use the USB recovery command loop, partition logs, or a fixed payload address.
console=out/'src/console.c'
console.write_text(console.read_text().replace('POCO X5 Pro','RAM boot'))
log=out/'src/logstore.c'
s=log.read_text()
log.write_text(s[s.index('static char out_buf'):s.index('static void\nwrite_logs')]+'''
static void write_logs(const char *klog,uint64_t len) { compose_logs(klog,len); }
static void flush_log(void) {}
''')
ufs=out/'src/ufs_service.c'
s=ufs.read_text()
for call in ('bio->write_blocks(bio, bio->media->media_id, lba, bytes, block_buffer)','bio->flush_blocks(bio)'):
    assert s.count(call)==1
    s=s.replace(call,'(EFI_ERROR_BIT | 8)')
ufs.write_text(s)
# Bound RAM use and suppress the optional low-DMA allocation. No peripheral needs it.
win=out/'src/window.c'
s=win.read_text()
assert s.count('if (low_dma == 0)')==1
win.write_text(s.replace('if (low_dma == 0)','if (0)'))
conv=out/'src/conventions.h'
s=conv.read_text().replace('0x1F0000000ULL','0x60000000ULL')
assert '0x60000000ULL' in s
conv.write_text(s)
kernel=lab/'bolt.macho'
root=lab/'root.img'
assert b'Razer Phone 2' in kernel.read_bytes()
args='-v rd=md0 console_screen=1 gpu=0 ufs=0'
run(sys.executable,src/'mkpayload.py','-o','ram.bin','--cmdline='+args,'kernel='+str(kernel),'ramdisk='+str(root))
raw=(out/'ram.bin').read_bytes()
assert len(raw)<0x4000000
prefix=f'''#include "efi.h"
extern const uint8_t boot_blob[{len(raw)}];
#define PAYLOAD_BASE ((uint64_t)(uintptr_t)boot_blob)
#define PAYLOAD_MAX_SIZE {len(raw)}ULL
#define PAYLOAD_CRC {zlib.crc32(raw)}u
#define KERNEL_LENGTH {kernel.stat().st_size}
#define ROOT_LENGTH {root.stat().st_size}
#define TEST_ARGS "{args}"
'''
(out/'one.c').write_text(prefix+loader+(here/'entry.c').read_text())
(out/'data.S').write_text('.section .rdata,"dr"\n.balign 16\n.globl boot_blob\nboot_blob:\n.incbin "ram.bin"\n')
cc=[lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin','-fno-stack-protector','-fshort-wchar','-mgeneral-regs-only','-O1','-I.']
run(*cc,'-c','data.S','-o','data.obj')
for name in ['qemu','bolt']:
    path=out/name/'EFI/BOOT/BOOTAA64.EFI'
    path.parent.mkdir(parents=True,exist_ok=True)
    flags=['-DBOLT'] if name=='bolt' else []
    run(*cc,*flags,'-E','one.c','-o','one.i')
    pp=(out/'one.i').read_text()
    for op in ['->write_blocks(', '->flush_blocks(', '->set_variable(', 'usb_command_loop(']:
        assert op not in pp, op
    run(*cc,*flags,'-c','one.c','-o',name+'.obj')
    run(lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib','/base:0xA1000000','/Brepro','/out:'+str(path),name+'.obj','data.obj')
    data=path.read_bytes()
    assert data.count(raw)==1
    assert (b'Razer display or timer mismatch' in data)==(name=='bolt')
    print(name,len(data),hashlib.sha256(data).hexdigest())
