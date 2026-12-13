"""Exercise a 4 GiB allocation in QEMU only. No changes to any phone EFI."""
from pathlib import Path
import os,re,shutil,subprocess,sys
from userspace import verify_pid1

lab=Path(sys.argv[1]).resolve()
stage=lab/'usb-log05'
work=stage/'memory-qemu'
work.mkdir(exist_ok=True)
for name in ['log.c','compressed.obj','decode.obj','export.h','reply.h','efi.h',
             'identity.h','board_table.h','platforms.h','kconfig.h','user_boards.h','string.h']:
    shutil.copyfile(stage/name,work/name)
shutil.copytree(stage/'src',work/'src',dirs_exist_ok=True)
header=work/'src/conventions.h'
s=header.read_text()
if s.count('0x60000000ULL')!=1: raise ValueError('Unexpected memory limit')
header.write_text(s.replace('0x60000000ULL','0x100000000ULL'))
def run(*cmd):
    subprocess.run(cmd,check=True,cwd=work)
run(lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin',
    '-fno-stack-protector','-fshort-wchar','-mgeneral-regs-only','-O2','-I.','-I'+str(lab/'lz'),
    '-c','log.c','-o','diag.obj')
run(lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib',
    '/base:0xA1000000','/Brepro','/out:virt.efi','diag.obj','compressed.obj','decode.obj')
if 'boltlog05'.encode('utf-16le') in (work/'virt.efi').read_bytes():
    raise ValueError('Unexpected hardware target')
os.environ['QEMU_MEMORY']='6144M'
log=work/'virtual.log'
run('bash',lab/'hakios/tools/bolt-test.sh','--until','XNU returned','--seconds','60',
    '--log',log,work/'virt.efi')
data=log.read_bytes()
if not re.search(rb'phys window [0-9a-f]+ size 100000000, claim status 0',data) or b'POST PID 1 log ready' not in data:
    raise ValueError('4 GiB virtual window or log return not confirmed')
print('PASS QEMU 4096 MiB, PID 1 and child, timer ms',verify_pid1(data))
