"""QEMU controls for the three Test 09 programs. Never package a phone image."""
from pathlib import Path
import os, re, shutil, subprocess, sys, tempfile

lab = Path(sys.argv[1]).resolve()
base = lab/'usb-log09'
original = base/'payload'
src = Path(__file__).resolve().parents[2]
env = dict(os.environ, XNU_CLANG_DIR=str(lab/'bin'), QEMU_MEMORY='3072M',
           PATH=str(lab/'bin')+':'+os.environ['PATH'])
programs = ('bolt-dynamic','bolt-chain','bolt-indirect')
cases = [
    ('base', 2, 7, [71,95,42]),
    ('leaf', 4, 7, [73,99,44]),
    ('stage', 2, 9, [71,97,44]),
    ('missing-stage', 2, None, [71,111,111]),
    ('missing-leaf', None, 7, [111,111,111]),
]

def run(*args):
    subprocess.run(args,cwd=lab,env=env,check=True)

def build(other,bias,bonus):
    for name in ('bin','hakios','kernel'):
        (other/name).symlink_to((original/name).resolve())
    shutil.copytree(original/'tools',other/'tools',symlinks=True)
    shutil.copyfile(original/'bolt.macho',other/'bolt.macho')
    env.update(BOLT_BIAS=str(bias or 2),STAGE_BONUS=str(bonus or 7))
    script=other/'tools/qemu-root.sh'
    body=script.read_text()
    mark='python3 "$HERE/tools/apfs/mkapfs.py"'
    if body.count(mark)!=1:
        raise ValueError('Root builder changed')
    for n,value in [('Bolt',bias),('Stage',bonus)]:
        if value is None:
            body=body.replace(mark,f'mv "$W/root/usr/lib/lib{n}.dylib" "$W/omitted"\n'+mark)
    script.write_text(body)
    run('bash',script,other/'root.img')
    run(sys.executable,'-B',src/'package.py',other)

def check(path,label,bias,bonus,expected):
    root=(path/'root.img').read_bytes()
    for name in (*programs,'init.macho','dyld'):
        if root.count((original/name).read_bytes())!=1:
            raise ValueError('Changed executable '+name)
    for name,values,choice in [('Bolt',(2,4),bias),('Stage',(7,9),bonus)]:
        for v in values:
            if root.count((original/f'lib{name}{v}.dylib').read_bytes())!=int(choice==v):
                raise ValueError('Wrong library '+name)
    log=base/f'compare-{label}.log'
    commands=''.join(f'fork /bin/{program}\n' for program in programs)
    run('bash', lab/'hakios/tools/bolt-test.sh','--until','a shell on the console',
        '--type',commands,'--after','3','--seconds','60','--log',log,
        path/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI')
    data=log.read_bytes().replace(b'\r',b'')
    rows=re.findall(rb'# fork /bin/([\w-]+)\nfork: child \d+ ran it and exited with (\d+)\n',data)
    if [(n.decode(),int(code)) for n,code in rows]!=list(zip(programs,expected)) or b'panic(cpu' in data:
        raise ValueError((label,rows))
    print('PASS',label,expected,flush=True)

for label,bias,bonus,expected in cases:
    if label=='base':
        check(original,label,bias,bonus,expected)
    else:
        with tempfile.TemporaryDirectory(dir=base) as temp:
            build(Path(temp),bias,bonus)
            check(Path(temp),label,bias,bonus,expected)
