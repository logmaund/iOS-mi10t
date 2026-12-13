"""Swap only the library implementation in a second QEMU root and check both exits."""
from pathlib import Path
import os, re, shutil, subprocess, sys

lab = Path(sys.argv[1]).resolve()
base = lab/'usb-log08'
original, other = base/'payload', base/'comparison'
src = Path(__file__).resolve().parents[2]
env = dict(os.environ, BOLT_BIAS='4', XNU_CLANG_DIR=str(lab/'bin'),
           QEMU_MEMORY='3072M', PATH=str(lab/'bin')+':'+os.environ['PATH'])

def run(*argv):
    subprocess.run(argv, cwd=lab, env=env, check=True)

other.mkdir(exist_ok=True)
(other/'tools').mkdir(exist_ok=True)
for name in ('bin','lz','hakios','kernel','tools/apfs'):
    path = other/name
    if not path.exists():
        path.symlink_to((original/name).resolve())
    if path.resolve() != (original/name).resolve():
        raise ValueError(path)
shutil.copytree(original/'tools',other/'tools',dirs_exist_ok=True,
                ignore=shutil.ignore_patterns('apfs'))
shutil.copyfile(original/'bolt.macho',other/'bolt.macho')
run('bash',other/'tools/qemu-root.sh',other/'root.img')
for name in ('bolt-dynamic','init.macho','dyld','libBolt2.dylib','libBolt4.dylib'):
    if (original/name).read_bytes() != (other/name).read_bytes():
        raise ValueError('Changed file '+name)
for tool in ('package','compress'):
    run(sys.executable,'-B',src/(tool+'.py'),other)
for path,bias in ((original,2),(other,4)):
    root = (path/'root.img').read_bytes()
    for name in ('bolt-dynamic','init.macho','dyld',f'libBolt{bias}.dylib'):
        if root.count((original/name).read_bytes()) != 1:
            raise ValueError(name)
    if (original/f'libBolt{6-bias}.dylib').read_bytes() in root:
        raise ValueError('Unexpected second library')
    log = base/f'compare-{bias}.log'
    run('bash', lab/'hakios/tools/bolt-test.sh','--until','a shell on the console',
        '--type','fork /bin/bolt-dynamic\n','--after','2','--seconds','60',
        '--log',log,path/'packed/qemu/EFI/BOOT/BOOTAA64.EFI')
    data = log.read_bytes().replace(b'\r',b'')
    status = re.findall(rb'fork: child \d+ ran it and exited with (\d+)\n',data)
    if status != [str(69+bias).encode()] or b'panic(cpu' in data:
        raise ValueError(status)
    print('PASS unchanged program and linker, bias',bias,'exit',69+bias)
