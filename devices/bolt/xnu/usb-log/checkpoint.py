"""QEMU only. Reuse the USB Test 02 kernel and test its early return independently."""
import os
from pathlib import Path
import subprocess
import sys

lab=Path(sys.argv[1]).resolve()
out=lab/'usb-log02'
code=(out/'log.c').read_text()
if code.count('run_kernel(0,0)')!=1:
    raise RuntimeError('Unexpected loader entry')
code=code.replace('run_kernel(0,0)','run_kernel(1,21)')
src=(out/'src/run.c').read_text()
if src.count('if (timed_log) {\n            const char *flag=')!=1:
    raise RuntimeError('Unexpected boot argument selection')
src=src.replace('if (timed_log) {\n            const char *flag=', 'if (0) {\n            const char *flag=')
src=src.replace('if (timed_log) kernel_budget=15;', '')
(out/'checkpoint_run.c').write_text(src)
code=code.replace('#include "src/run.c"','#include "checkpoint_run.c"')
code=code.replace('timed_log=request_log_mode();','timed_log=0;')
code=code.replace('if (timed_log) returned_log();','returned_log();')
(out/'checkpoint.c').write_text(code)
def run(*args):
    subprocess.run(args,cwd=out,check=True)
run(lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin',
    '-fno-stack-protector','-fshort-wchar','-mgeneral-regs-only','-O2','-I.','-Isrc',
    '-I'+str(lab/'lz'),'-c','checkpoint.c','-o','checkpoint.obj')
run(lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib',
    '/base:0xA1000000','/Brepro','/out:checkpoint.efi','checkpoint.obj','compressed.obj','decode.obj')
log=out/'checkpoint.log'
os.environ['QEMU_MEMORY']='3072M'
run('bash',lab/'hakios/tools/bolt-test.sh','--until','XNU returned','--seconds','60',
    '--log',log,out/'checkpoint.efi')
data=log.read_bytes()
if b'STOPPED AT CHECKPOINT 21' not in data or b'loader_return_after=' in data or b'POST back in UEFI' not in data:
    raise RuntimeError('Checkpoint condition not met')
print('PASS early return without the timer')
