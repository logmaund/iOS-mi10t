"""Prepare the log-capable loader separately from the photographed baseline."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys
if not __debug__: raise RuntimeError('Enable assertions')
lab=Path(sys.argv[1]).resolve()
here=Path(__file__).resolve().parent
stage=lab/'usb-log03'
stage.mkdir(exist_ok=True)
os.chdir(stage)
def run(*args):
    subprocess.run(args,check=True)
def pinned(p,sha):
    assert hashlib.sha256(p.read_bytes()).hexdigest()==sha,p
    return p.read_text()
def replace(text,a,b):
    assert text.count(a)==1,a
    return text.replace(a,b)
s=lab/'standalone'
shutil.copytree(s/'src','src',dirs_exist_ok=True)
for f in ('efi.h','identity.h','platforms.h','board_table.h','kconfig.h','user_boards.h','string.h','compressed.S','ram.lzma'):
    shutil.copyfile(s/f,f)
for f in ('reply.h','export.h'):
    shutil.copyfile(here/f,f)
assert (s/'ram.lzma').read_bytes() in (lab/'known-good/bolt-02/extracted.efi').read_bytes()
# Use HakiOS's descriptor and startup code, never its USB command processor.
usb=pinned(lab/'hakios/arch/arm64/boot/src/usb.c','647386995d9eedd65f2d4672dd73150e6e42824fc2b09fb6ffbdb95b842b9bd0')
usb=usb[usb.index('#define USB_EP_OUT'):usb.index('/*\n * Pump controller events')]
usb=replace(usb,'(1024 * 1024)','65536')
for name in ('prod','serial'):
    line=next(l for l in usb.splitlines() if 'usb_str_'+name+'[' in l)
    usb=replace(usb,line,line.split('=')[0]+'= { 20, 3, '+', '.join(repr(c)+', 0' for c in 'boltlog03')+' };')
usb=replace(usb,'efi_status s = USB->start_ex(&set);','''if (!USB || !USB->start_ex || !USB->handle_event || !USB->send ||
        !USB->allocate_transfer_buffer) return 0;
    efi_status s = USB->start_ex(&set);''')
Path('usb_start.h').write_text(usb)
code=pinned(s/'packed.c','f55968b55bfb37caa2439fc8ef62d6133a8278fddd916cd34d1a2767f2fa290c')
code=replace(code,'#include "src/run.c"','static int timed_log, checkpoint_test;\n#include "src/run.c"')
code=replace(code,'// Local UEFI entry.', '#include "export.h"\n// Local UEFI entry.')
code=replace(code,'    if (!run_kernel(0,0))','''    int selection=request_log_mode();
    timed_log=selection==2;
    checkpoint_test=selection==1;
    if (selection && !before_kernel()) {
        print("PRE stopped. XNU has not started. Restart in 30 seconds.\\n");
        BS->stall(30000000);
        reboot();
    }
    if (!run_kernel(0,0))''')
code=replace(code,'    print("XNU returned.', '    if (selection) returned_log();\n    print("XNU returned.')
code=replace(code,'if (!run_kernel(0,0)) return stop_boot("Kernel handoff failed");',
             'if (!run_kernel(checkpoint_test,checkpoint_test?21:0)) { if (selection) { print("Handoff failed\\n"); BS->stall(20000000); reboot(); } return stop_boot("Kernel handoff failed"); }')
Path('log.c').write_text(code)
r=pinned(s/'src/run.c','f45c44e11d802e97f63a3a760ab2055d8b5be1e45cc525ff82e4984d2c1aaca4')
r=replace(r,'int own_serial = 0;', '''if (timed_log) kernel_budget=15;
    int own_serial = 0;''')
r=replace(r,'const char *c = base_cmdline;', '''const char *c = base_cmdline;
        if (timed_log) {
            const char *flag="loader_return_after=15 ";
            while (*flag) ba->commandLine[n++]=*flag++;
        }''')
Path('src/run.c').write_text(r)
assert 'write_blocks(' not in Path('src/ufs_service.c').read_text()
assert 'write_blocks(' not in Path('src/logstore.c').read_text()
cc=[lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin','-fno-stack-protector','-fshort-wchar','-mgeneral-regs-only','-O2','-I.','-I'+str(lab/'lz')]
run(*cc,'-c','compressed.S','-o','compressed.obj')
run(*cc,'-c',lab/'lz/LzmaDec.c','-o','decode.obj')
for name in ('qemu','qemu-timer','bolt'):
    target=stage/(name+'.efi')
    run(*cc,*({'bolt':['-DBOLT'],'qemu-timer':['-DTEST_TIMER']}.get(name,[])),'-c','log.c','-o','log.obj')
    run(lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib','/base:0xA1000000','/Brepro','/out:'+str(target),'log.obj','compressed.obj','decode.obj')
    data=target.read_bytes()
    assert data.count(Path('ram.lzma').read_bytes())==1
    assert (b'Razer display or timer mismatch' in data)==(name=='bolt')
    assert ('boltlog03'.encode('utf-16le') in data)==(name=='bolt')
    print(name,len(data),hashlib.sha256(data).hexdigest())
