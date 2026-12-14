"""Prepare the log-capable loader separately from the photographed baseline."""
from pathlib import Path
import lzma, hashlib, os, shutil, subprocess, sys
if not __debug__: raise RuntimeError('Enable assertions')
lab=Path(sys.argv[1]).resolve()
here=Path(__file__).resolve().parent
from profiles import test_number, WORKERS_SHA
test=test_number(sys.argv[2:])
timer=test>=6
pid1=test>=5
stage=lab/f'usb-log{test:02}'
serial=f'boltlog{test:02}'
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
s=stage/'payload/standalone'
shutil.copytree(s/'src','src',dirs_exist_ok=True)
for f in ('efi.h','identity.h','platforms.h','board_table.h','kconfig.h','user_boards.h','string.h','compressed.S','ram.lzma'):
    shutil.copyfile(s/f,f)
for f in ('reply.h','export.h'):
    shutil.copyfile(here/f,f)
raw=(s/'ram.bin').read_bytes()
kernel=(stage/'payload/bolt.macho').read_bytes()
root=(stage/'payload/root.img' if pid1 else lab/'root.img').read_bytes()
if pid1:
    if test>=7:
        assert hashlib.sha256(kernel).hexdigest()=='9c12c660b9c19124502cc2e7c5fdcf2a64b1e05641d8d7e0d143408cd14bda19'
        init=(stage/'payload/init.macho').read_bytes()
        assert root.count(init)==1 and bytes.fromhex('e00300911fec7c92') in init
        if test>=8:
            for name in ('bolt-dynamic','dyld','libBolt2.dylib'):
                assert root.count((stage/'payload'/name).read_bytes())==1,name
            assert (stage/'payload/libBolt4.dylib').read_bytes() not in root
            assert b'BOLT08 exec /bin/bolt-dynamic' in init
        if test>=9:
            for name in ('bolt-chain','bolt-indirect','libStage7.dylib'):
                assert root.count((stage/'payload'/name).read_bytes())==1,name
            assert (stage/'payload/libStage9.dylib').read_bytes() not in root
            for name in (b'bolt-chain',b'bolt-indirect'):
                assert b'BOLT09 exec /bin/'+name in init
        if test>=10:
            assert root.count((stage/'payload/bolt-c').read_bytes())==1
            assert b'BOLT10 exec /bin/bolt-c' in init
            assert (stage/'payload/ios-target').read_bytes()==b'iPhone13,1 27.0.1 24A446'
            for name in ('bolt.macho','dyld','bolt-dynamic','bolt-chain','bolt-indirect',
                         'libStage7.dylib','libBolt2.dylib'):
                assert (stage/'payload'/name).read_bytes()==(lab/'known-good/usb-log-test09/payload'/name).read_bytes(),name
        if test==11:
            worker=(stage/'payload/workers').read_bytes()
            assert hashlib.sha256(worker).hexdigest()==WORKERS_SHA and root.count(worker)==1
            assert init.count(b'BOLT11 exec /bin/workers')==1 and b'fork /bin/short' not in init
            for name in ('bolt.macho','dyld','bolt-dynamic','bolt-chain','bolt-indirect',
                         'libStage7.dylib','libBolt2.dylib','bolt-c','ios-target'):
                assert (stage/'payload'/name).read_bytes()==(lab/'known-good/usb-log-test10/payload'/name).read_bytes(),name
    elif timer:
        assert hashlib.sha256(root).hexdigest()=='b11d2dc15390ec5a6531c2462e39e306e2e038d4cbc5324bc9374f9ea5aa7cc5'
        assert kernel==(stage/'xnu/BUILD/obj/mach.development.bcm2837').read_bytes()
        assert 'bolt_timer_id(' in (stage/'xnu/osfmk/arm64/gic_v3_irq.c').read_text()
    else:
        assert hashlib.sha256(kernel).hexdigest()=='c133df048766258f538558475849c3929c53756bc807e52244bca43fdbc142d1'
    assert b'BOLT05 BEGIN PID 1' in root and b'bolt_diag=5' in root
else:
    assert hashlib.sha256(root).hexdigest()=='e99bf2ae476a038a1d9a4f7cdaec40172d3cf9b409ca808590fd23b700b50e82'
assert b'BOLT04 checkpoint 80' in kernel and raw.count(kernel)==raw.count(root)==1
assert lzma.decompress((s/'ram.lzma').read_bytes())==raw
# Use HakiOS's descriptor and startup code, never its USB command processor.
usb=pinned(lab/'hakios/arch/arm64/boot/src/usb.c','647386995d9eedd65f2d4672dd73150e6e42824fc2b09fb6ffbdb95b842b9bd0')
usb=usb[usb.index('#define USB_EP_OUT'):usb.index('/*\n * Pump controller events')]
usb=replace(usb,'(1024 * 1024)','65536')
for name in ('prod','serial'):
    line=next(l for l in usb.splitlines() if 'usb_str_'+name+'[' in l)
    usb=replace(usb,line,line.split('=')[0]+'= { 20, 3, '+', '.join(repr(c)+', 0' for c in serial)+' };')
usb=replace(usb,'efi_status s = USB->start_ex(&set);','''if (!USB || !USB->start_ex || !USB->handle_event || !USB->send ||
        !USB->allocate_transfer_buffer) return 0;
    efi_status s = USB->start_ex(&set);''')
Path('usb_start.h').write_text(usb)
baseline=pinned(lab/'standalone/packed.c','f55968b55bfb37caa2439fc8ef62d6133a8278fddd916cd34d1a2767f2fa290c')
code=(s/'packed.c').read_text()
def stable(text):
    return [x for x in text.splitlines() if not x.startswith(('#define COMPRESSED_SIZE ', '#define PAYLOAD_MAX_SIZE ', '#define PAYLOAD_CRC ', '#define KERNEL_LENGTH '))]
assert stable(code)==stable(baseline)
code=replace(code,'// Local UEFI entry.', '#include "export.h"\n// Local UEFI entry.')
code=replace(code,'    if (!run_kernel(0,0))','''    int selection=request_log_mode();
    if (selection && !before_kernel()) {
        print("PRE stopped. XNU has not started. Restart in 30 seconds.\\n");
        BS->stall(30000000);
        reboot();
    }
    if (!run_kernel(0,0))''')
code=replace(code,'    print("XNU returned.', '    if (selection) returned_log();\n    print("XNU returned.')
code=replace(code,'if (!run_kernel(0,0)) return stop_boot("Kernel handoff failed");',
             'if (!run_kernel(selection,selection?80:0)) { if (selection) { print("Handoff failed\\n"); BS->stall(20000000); reboot(); } return stop_boot("Kernel handoff failed"); }')
if pid1:
    code='#define PID1_DIAG 1\n'+code
    code=replace(code,'run_kernel(selection,selection?80:0)','run_kernel(selection,0)')
if timer:
    code='#define BOLT_TIMER 1\n'+code
if test>=7:
    code='#define BOLT_ALIGNED 1\n'+code
if test>=8:
    code='#define BOLT_DYNAMIC 1\n'+code
if test>=9:
    code='#define BOLT_MULTI 1\n'+code
if test>=10:
    code='#define BOLT_RUNTIME 1\n'+code
if test==11:
    code='#define BOLT_WORKERS 1\n'+code
Path('log.c').write_text(code)
r=pinned(s/'src/run.c','f45c44e11d802e97f63a3a760ab2055d8b5be1e45cc525ff82e4984d2c1aaca4')
if pid1:
    r=replace(r,'\t\tconst char *c = pi.cmdline;', '''if (have_checkpoint) {
            for (const char *arg="bolt_diag=5 "; *arg; ++arg) {
                if (n>=BOOT_LINE_LENGTH-1) return 0;
                ba->commandLine[n++]=*arg;
            }
        }
        const char *c = pi.cmdline;''')
    Path('src/run.c').write_text(r)
assert 'write_blocks(' not in Path('src/ufs_service.c').read_text()
assert 'write_blocks(' not in Path('src/logstore.c').read_text()
cc=[lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin','-fno-stack-protector','-fshort-wchar','-mgeneral-regs-only','-O2','-I.','-I'+str(lab/'lz')]
run(*cc,'-c','compressed.S','-o','compressed.obj')
run(*cc,'-c',lab/'lz/LzmaDec.c','-o','decode.obj')
for name in ('qemu','qemu-normal','bolt'):
    target=stage/(name+'.efi')
    run(*cc,*({'bolt':['-DBOLT'],'qemu-normal':['-DTEST_NORMAL']}.get(name,[])),'-c','log.c','-o','log.obj')
    run(lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib','/base:0xA1000000','/Brepro','/out:'+str(target),'log.obj','compressed.obj','decode.obj')
    data=target.read_bytes()
    assert data.count(Path('ram.lzma').read_bytes())==1
    assert (b'Razer display or timer mismatch' in data)==(name=='bolt')
    assert (serial.encode('utf-16le') in data)==(name=='bolt')
    print(name,len(data),hashlib.sha256(data).hexdigest())
