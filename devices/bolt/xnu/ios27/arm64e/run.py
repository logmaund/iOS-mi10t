"""Compare compiler-built ARM64 and ARM64e fixtures in an isolated QEMU RAM root."""
import hashlib, os, re, shutil, subprocess, sys
from pathlib import Path

here=Path(__file__).resolve().parent
src=here.parents[1]
apps=('arm64','arm64e')

def need(ok,message):
    if not ok: raise ValueError(message)

def sub(s,before,after):
    need(s.count(before)==1,'Source drift: '+before)
    return s.replace(before,after)

def build_root(lab,work,programs,compile_programs,*,libraries=None,helpers=(),resources=None):
    hak=lab/'hakios'
    vm=work/'vm'
    archive=lab/'known-good/usb-log-test10'
    tools=vm/'tools'
    tools.mkdir(parents=True,exist_ok=True)
    L=lab/'bin'
    env=dict(os.environ,XNU_CLANG_DIR=str(L),PATH=str(L)+':'+os.environ['PATH'])
    def call(*args):
        subprocess.run(args,cwd=vm,env=env,check=True)
    subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=archive,check=True)
    for name,real in [('bin',L),('hakios',hak),('kernel',hak/'kernel'),('tools/apfs',hak/'tools/apfs')]:
        if not (vm/name).exists(): (vm/name).symlink_to(real)
        need((vm/name).resolve()==real.resolve(),name)
    shutil.copyfile(archive/'payload/bolt.macho',vm/'bolt.macho')
    shutil.copytree(hak/'tools/qemu-init',tools/'qemu-init',dirs_exist_ok=True)
    main=tools/'qemu-init/main.c'
    text=sub(main.read_text(),r'mov x0, sp\n\tb _start_with_stack',r'mov x0, sp\n\tand sp, x0, #-16\n\tb _start_with_stack')
    insert='\tsay("a shell on the console:'
    commands=''.join('\t{ char cmd[]="fork /bin/'+a+'"; say("ARCH '+a+'\\n"); run(cmd); }\n' for a in programs)
    main.write_text(sub(text,insert,commands+'\tsay("ARCH finished\\n");\n'+insert))
    script=(hak/'tools/qemu-root.sh').read_text()
    mark='python3 "$HERE/tools/apfs/mkapfs.py"'
    binaries=(*programs,*helpers)
    need(len(set(binaries))==len(binaries) and
         all(re.fullmatch(r'[A-Za-z0-9_][A-Za-z0-9_.-]*',name) for name in binaries),'Guest executable names')
    copies=''.join('cp "$HERE/fixtures/bin/'+name+'" "$W/root/bin/"\n' for name in binaries)
    if libraries:
        copies+='mkdir -p "$W/root/usr/lib"\n'
        for name in libraries:
            need(re.fullmatch(r'[A-Za-z0-9_][A-Za-z0-9_.-]*',name),'Invalid guest library name')
            copies+='cp "$HERE/fixtures/usr/lib/'+name+'" "$W/root/usr/lib/"\n'
    for relative,data in (resources or {}).items():
        # Limit data fixtures to regular files under the guest's var tree.
        need(re.fullmatch(r'var/(?:[A-Za-z0-9_-]+/)+[A-Za-z0-9_-][A-Za-z0-9_.-]*',relative),'Guest resource path')
        srcfile=vm/'fixtures/data'/relative
        srcfile.parent.mkdir(parents=True,exist_ok=True)
        srcfile.write_bytes(data)
        copies+=f'mkdir -p "$W/root/{Path(relative).parent}"\n'
        copies+=f'cp "$HERE/fixtures/data/{relative}" "$W/root/{relative}"\n'
    (tools/'qemu-root.sh').write_text(sub(script,mark,'mkdir -p "$W/root/bin"\n'
        + copies + mark))
    bindir=vm/'fixtures/bin'
    bindir.mkdir(parents=True,exist_ok=True)
    compile_programs(bindir,call)
    libdir=vm/'fixtures/usr/lib'
    if libraries:
        libdir.mkdir(parents=True,exist_ok=True)
        for name,path in libraries.items():
            shutil.copy2(path,libdir/name)
    call('bash',tools/'qemu-root.sh',vm/'root.img')
    root=(vm/'root.img').read_bytes()
    for arch in binaries:
        need(root.count((bindir/arch).read_bytes())==1,'Unexpected app '+arch)
    for name,path in (libraries or {}).items():
        need(root.count(path.read_bytes())==1,'Unexpected library '+name)
    return vm/'root.img'

def package_guest(lab,work,programs,compile_programs):
    vm=build_root(lab,work,programs,compile_programs).parent
    package=(src/'package.py').read_text()
    need(hashlib.sha256(package.encode()).hexdigest()=='e9eddb0f9b8da835e84485a05bd9b660ef4d21f923aa92a97c556fdb1200a0d1','Review changed packaging')
    package=sub(package,'here=Path(__file__).resolve().parent','here=Path('+repr(str(src))+')')
    package=sub(package,"for name in ['qemu','bolt']:","for name in ['qemu']:")
    (vm/'package.py').write_text(package)
    L=lab/'bin'
    env=dict(os.environ,XNU_CLANG_DIR=str(L),PATH=str(L)+':'+os.environ['PATH'])
    subprocess.run([sys.executable,'-B',vm/'package.py',vm],cwd=vm,env=env,check=True)
    return vm/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'

def build(lab):
    hak=lab/'hakios'
    L=lab/'bin'
    work=lab/'storage-lab/arm64e'
    def compile_programs(bindir,call):
        for arch in apps:
            obj=work/(arch+'.o')
            file=bindir/arch
            call(L/'clang','-target',arch+'-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
                 '-I',hak/'tools/qemu-init','-fno-stack-protector','-Wall','-Wextra','-Werror',
                 '-c',here/'probe.c','-o',obj)
            call('/usr/bin/ld','-static','-arch',arch,'-platform_version','ios','16.5','16.5',
                 '-e','_start',obj,'-o',file)
            file.chmod(0o700)
            details=subprocess.check_output([L/'llvm-otool','-hv','-l',file],text=True)
            (work/(arch+'.headers')).write_text(details)
            listing=subprocess.check_output([L/'llvm-objdump','-d',file],text=True)
            (work/(arch+'.listing')).write_text(listing)
            need('LC_UNIXTHREAD' in details and 'LC_LOAD_DYLIB' not in details and
                 'LC_LOAD_DYLINKER' not in details and 'LC_DYLD_CHAINED_FIXUPS' not in details,'Not standalone')
            need((file.read_bytes()[8]&255)==(2 if arch=='arm64e' else 0),'CPU subtype')
            for instruction in ['blraa','blraaz','pacia','retab']:
                present=re.search(r'\b'+instruction+r'\b',listing) is not None
                need(present==(arch=='arm64e'),instruction)
    return package_guest(lab,work,apps,compile_programs)

def check(text,cpu):
    text=text.replace('\r','')
    need(text.count('ARCH finished')==1 and 'panic(cpu' not in text and
         'a shell on the console' in text,'Guest did not finish normally')
    rows=[s for s in text.splitlines() if s.startswith(('ARCH ','ABI ','fork: '))]
    rows=[re.sub(r'^fork: child \d+ ','fork: child ',s) for s in rows]
    expected=[]
    for arch,status in zip(apps,[65,66]):
        expected.extend(['ARCH '+arch,'ABI '+arch+' entered','ABI callback representations identical',
                         'ABI four calls passed','fork: child ran it and exited with '+str(status)])
    need(rows==expected+['ARCH finished'],rows)
    if cpu=='cortex-a55':
        need('a64emu:' in text and 'BLRAA*' in text,'Expected guest instruction emulation')
    return f'PASS {cpu}: ARM64 and ARM64e returned expected results, no signature distinction observed'

def run(lab):
    work=lab/'storage-lab/arm64e'
    efi=build(lab)
    before=hashlib.sha256(efi.read_bytes()).hexdigest()
    results=['EFI SHA-256 '+before]
    for cpu in ('max','cortex-a55'):
        log=work/(cpu+'.log')
        need(hashlib.sha256(efi.read_bytes()).hexdigest()==before,'Different EFI between runs')
        subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until','ARCH finished|panic\\(|a shell on the console',
                        '--seconds','60','--log',log,efi],cwd=lab,check=True,timeout=90,
                       env=dict(os.environ,QEMU_CPU=cpu,QEMU_MEMORY='3072M'))
        line=check(log.read_text(errors='replace'),cpu)
        print(line,flush=True)
        results.append(line)
    (work/'summary.log').write_text('\n'.join(results)+'\n')

if __name__=='__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve())
