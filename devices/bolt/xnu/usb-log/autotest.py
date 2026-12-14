"""Build a test root. Without a hardware profile it runs in QEMU only."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys

from profiles import WORKERS_SHA
here = Path(__file__).resolve().parent
lab = Path(sys.argv[1]).resolve()
workers = sys.argv[2:] == ['--workers']
runtime = workers or sys.argv[2:] == ['--runtime']
multi = runtime or sys.argv[2:] == ['--multi']
dynamic = multi or sys.argv[2:] == ['--dynamic']
aligned = dynamic or sys.argv[2:] == ['--aligned']
pid1 = aligned or sys.argv[2:] == ['--pid1']
version = 11 if workers else 10 if runtime else 9 if multi else 8 if dynamic else 7 if aligned else 5
out = lab / f'usb-log{version:02}/payload' if pid1 else lab / 'bolt-init-check'
out.mkdir(exist_ok=True, parents=True)
hak = lab / 'hakios'
env = dict(os.environ, XNU_CLANG_DIR=str(lab/'bin'), QEMU_MEMORY='3072M',
           PATH=str(lab/'bin')+':'+os.environ['PATH'])
if dynamic:
    env['BOLT_BIAS']='2'
    env['STAGE_BONUS']='7'
def run(*cmd):
    subprocess.run(cmd, cwd=out, env=env, check=True)

def pinned(path, sha):
    if hashlib.sha256(path.read_bytes()).hexdigest() != sha:
        raise ValueError(path)
    return path.read_text()

for name in ['bin','lz','hakios','tools/apfs','kernel']:
    target = out / name
    source = lab / name if '/' not in name and name != 'kernel' else hak / name
    target.parent.mkdir(parents=True, exist_ok=True)
    if not target.exists():
        target.symlink_to(source)
    if target.resolve() != source.resolve():
        raise ValueError(target)
kernel = lab / 'known-good/usb-log-test04/payload/bolt.macho'
if aligned:
    kernel = lab / 'known-good/usb-log-test06/payload/bolt.macho'
    if hashlib.sha256(kernel.read_bytes()).hexdigest() != '9c12c660b9c19124502cc2e7c5fdcf2a64b1e05641d8d7e0d143408cd14bda19':
        raise ValueError('Expected the archived Test 06 kernel')
elif hashlib.sha256(kernel.read_bytes()).hexdigest() != 'c133df048766258f538558475849c3929c53756bc807e52244bca43fdbc142d1':
    raise ValueError('Expected the archived Test 04 kernel')
if workers:
    archive=lab/'known-good/usb-log-test10'
    for manifest in ('SHA256SUMS','capture.sha256'):
        subprocess.run(['shasum','-a','256','-c',manifest],cwd=archive,check=True)
    if kernel.read_bytes()!=(archive/'payload/bolt.macho').read_bytes():
        raise ValueError('Test 10 kernel mismatch')
    kernel=archive/'payload/bolt.macho'
shutil.copyfile(kernel, out/'bolt.macho')
script = pinned(hak/'tools/qemu-root.sh','98ab359e76e5176f923a18fead17328c8969aaa248f28ecb85fd61c4948ba746')
if pid1:
    shutil.copyfile(here/'child.c',out/'tools/child.c')
    mark='python3 "$HERE/tools/apfs/mkapfs.py"'
    if aligned:
        script=script.replace('chmod 755 "$W/root/sbin/launchd"', 'chmod 755 "$W/root/sbin/launchd"\ncp "$W/root/sbin/launchd" "$HERE/init.macho"')
    if script.count(mark)!=1: raise ValueError(mark)
    additions=(here/'child.sh').read_text()
    if dynamic:
        shutil.copytree(here/'dynamic',out/'tools/dynamic',dirs_exist_ok=True)
        additions+=(here/'dynamic/build.sh').read_text()
    if multi:
        shutil.copytree(here/'multi',out/'tools/multi',dirs_exist_ok=True)
        shutil.copyfile(here/'multi/linker.c',out/'tools/dynamic/linker.c')
        additions+=(here/'multi/build.sh').read_text()
    if runtime:
        from runtime.target import label
        (out/'ios-target').write_text(label(lab/'ios-inputs/24A446'))
        shutil.copytree(here/'runtime',out/'tools/runtime',dirs_exist_ok=True)
        additions+=(here/'runtime/build.sh').read_text()
    if workers:
        # Use exactly the guest program that passed both kernel tests.
        binary=lab/'storage-lab/pac-kernel/workers/vm/fixtures/bin/workers'
        if hashlib.sha256(binary.read_bytes()).hexdigest()!=WORKERS_SHA:
            raise ValueError('Run the verified ARM64 workers suite first')
        shutil.copyfile(binary,out/'workers')
        additions+='\ncp "$HERE/workers" "$W/root/bin/workers"\nchmod 755 "$W/root/bin/workers"\n'
    script=script.replace(mark,additions+mark)
(out/'tools/qemu-root.sh').write_text(script)
shutil.copytree(hak/'tools/qemu-init', out/'tools/qemu-init', dirs_exist_ok=True)
main = out/'tools/qemu-init/main.c'
source = pinned(main,'5427e5e92ffbb1457fbd76b55d8498b00323c1a32b637e38a3bb7a17f8628292')
if aligned:
    # Preserve argc/argv at the exact address supplied by XNU. Align the working
    # SP before the compiler's function prologue first touches it.
    old = r'mov x0, sp\n\tb _start_with_stack'
    new = r'mov x0, sp\n\tand sp, x0, #-16\n\tb _start_with_stack'
    if source.count(old) != 1: raise ValueError('Unexpected ARM64 entry')
    source = source.replace(old,new)
where = '\tsay("a shell on the console:'
if source.count(where) != 1:
    raise ValueError('Unexpected shell')
# The existing interpreter modifies its input. Use writable arrays and a fixed set of commands.
extra = r'''	say("BEGIN local PID 1 checks\n");
	char process[] = "fork";
	char pipe_test[] = "pipe bolt04";
	char port[] = "mach 64";
	char events[] = "kevent 2";
	run(process);
	run(pipe_test);
	run(port);
	run(events);
	say("END local PID 1 checks\n");
'''
if pid1:
    entry='__asm__(".globl _start'
    assert source.count(entry)==1
    check=(here/'pid1-check.h').read_text()
    if dynamic:
        mark='    run(pipe_test);'
        if check.count(mark)!=1: raise ValueError(mark)
        check=check.replace(mark,r'''    char dynamic[] = "fork /bin/bolt-dynamic";
    say("BOLT08 exec /bin/bolt-dynamic\n");
    run(dynamic);
'''+mark)
    if multi:
        for program in ('chain','indirect'):
            check=check.replace(mark, f'    char {program}[] = "fork /bin/bolt-{program}";\n'
                               f'    say("BOLT09 exec /bin/bolt-{program}\\n");\n'
                               f'    run({program});\n'+mark)
    if runtime:
        check=check.replace(mark,r'''    char runtime[] = "fork /bin/bolt-c /etc/ios-target";
    say("BOLT10 exec /bin/bolt-c\n");
    run(runtime);
'''+mark)
    if workers:
        check=check.replace(mark,r'''    char jobs[] = "fork /bin/workers";
    say("BOLT11 exec /bin/workers\n");
    run(jobs);
'''+mark)
    source=source.replace(entry,check+'\n'+entry)
    extra='\tbolt_check();\n'
    # Poll with zero timeout. If timer delivery fails, still try to report earlier results.
    proc=out/'tools/qemu-init/processes.c'
    text=pinned(proc,'0a03db30b0017c938bbf767e746fe57d0950a681a3f602945a63f0a6b720060a')
    original=text
    text=text[text.index('void\ncommand_kevent('):]
    text=text[:text.index('\n}\n')+3].replace('command_kevent(', 'bolt_kevent(')
    a=text.index('\twhile (fired < count) {', text.index('bolt_kevent('))
    b=text.index('\t\tfired +=',a)
    text=text[:a]+"""	int64_t poll[2] = {0,0};
	for (unsigned tries = 0; fired < count && tries < 1000000; ++tries) {
		long n = syscall6(SYS_kevent, kq, 0, 0, (long)&event, 1, (long)poll);
		if (now_us() - start > 1500000) break;
		if (!n) continue;
		if (n != 1 || event.filter != EVFILT_TIMER) break;
"""+text[b:]
    proc.write_text(original+'\n'+text.replace('(long)&event, 1, 0) == 1 && event.filter == EVFILT_READ && event.data == 5',
                                 '(long)&event, 1, (long)poll) == 1 && event.filter == EVFILT_READ && event.data == 5',1))
main.write_text(source.replace(where, extra+where))
run('bash',out/'tools/qemu-root.sh',out/'root.img')
for name in ['package','compress']:
    run(sys.executable,'-B',here.parent/(name+'.py'),out)
if pid1:
    sys.exit(0)
log = out / 'autotest.log'
run('bash',hak/'tools/bolt-test.sh','--until','a shell on the console','--seconds','60',
    '--log',log,out/'packed/qemu/EFI/BOOT/BOOTAA64.EFI')
from userspace import verify
text = log.read_bytes()
begin = text.index(b'BEGIN local PID 1 checks')
end = text.index(b'END local PID 1 checks',begin)
if not (b'user space: /sbin/launchd, pid 1' in text[:begin] and b'a shell on the console' in text[end:]):
    raise RuntimeError('Missing PID 1 or shell')
verify(text[begin:end])
print('PASS unattended QEMU PID 1 checks and shell')
