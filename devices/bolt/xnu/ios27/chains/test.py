"""Emulate our plain ARM64 fixtures on the archived Test 10 kernel. No hardware access."""
from pathlib import Path
import hashlib, os, re, shutil, subprocess, sys

here=Path(__file__).resolve().parent
src=here.parents[1]
lab=Path(sys.argv[1]).resolve()
work=lab/'storage-lab/chains'
hak=lab/'hakios'
archive=lab/'known-good/usb-log-test10'
vm=work/'vm'
env=dict(os.environ,XNU_CLANG_DIR=str(lab/'bin'),QEMU_MEMORY='3072M',PATH=str(lab/'bin')+':'+os.environ['PATH'])
cases={
    'a55':('libBolt2.dylib','libStage7.dylib',[57,57]),
    'base':('libBolt2.dylib','libStage7.dylib',[57,57]),
    'leaf':('libBolt4.dylib','libStage7.dylib',[61,61]),
    'stage':('libBolt2.dylib','libStage9.dylib',[59,59]),
    'ordinary':('libBolt2.dylib','ordinary.dylib',[59,119]),
    'missing':(None,'libStage7.dylib',[111,111]),
}
def require(ok,message):
    if not ok: raise ValueError(message)

def sub(s,a,b):
    require(s.count(a)==1,a)
    return s.replace(a,b)

def call(*args,cwd=work):
    subprocess.run(args,cwd=cwd,check=True,env=env)

def prepare():
    (vm/'tools').mkdir(parents=True,exist_ok=True)
    call('shasum','-a','256','-c','SHA256SUMS',cwd=archive)
    for name,target in [('bin',lab/'bin'),('hakios',hak),('kernel',hak/'kernel'),('tools/apfs',hak/'tools/apfs')]:
        if not (vm/name).exists(): (vm/name).symlink_to(target)
        require((vm/name).resolve()==target.resolve(),name)
    shutil.copyfile(archive/'payload/bolt.macho',vm/'bolt.macho')
    call('bash',here/'fixture.sh',work,lab/'bin',hak)
    for app in ['direct','relay','libStage7.dylib','ordinary.dylib','libBolt2.dylib']:
        details=subprocess.check_output(['/usr/bin/dyld_info','-linked_dylibs','-fixups',work/app],text=True)
        (work/(app+'.txt')).write_text(details)
        if app in ('direct','relay'):
            require('rebase' in details and details.count(' bind ')==2,app)
            require(('libStage/_bolt_calculate' in details)==(app=='relay'),app)
    shutil.copytree(hak/'tools/qemu-init',vm/'tools/qemu-init',dirs_exist_ok=True)
    main=vm/'tools/qemu-init/main.c'
    text=sub(main.read_text(),r'mov x0, sp\n\tb _start_with_stack',r'mov x0, sp\n\tand sp, x0, #-16\n\tb _start_with_stack')
    insert='\tsay("a shell on the console:'
    body=''
    for app in ['direct','relay']:
        body+='\t{ char cmd[]="fork /bin/'+app+'"; say("CHAIN '+app+'\\n"); run(cmd); }\n'
    main.write_text(sub(text,insert,body+'\tsay("CHAIN finished\\n");\n'+insert))
    script=(hak/'tools/qemu-root.sh').read_text()
    mark='python3 "$HERE/tools/apfs/mkapfs.py"'
    script=sub(script,mark,'cp -R "$HERE/fixtures/." "$W/root/"\n'+mark)
    (vm/'tools/qemu-root.sh').write_text(script)
    script=(src/'package.py').read_text()
    require(hashlib.sha256(script.encode()).hexdigest()=='e9eddb0f9b8da835e84485a05bd9b660ef4d21f923aa92a97c556fdb1200a0d1','Review updated packer')
    script=sub(script,'here=Path(__file__).resolve().parent','here=Path('+repr(str(src))+')')
    script=sub(script,"for name in ['qemu','bolt']:","for name in ['qemu']:")
    (vm/'package.py').write_text(script)

def test(label):
    env['QEMU_CPU']='cortex-a55' if label=='a55' else 'cortex-a76'
    leaf,stage,expected=cases[label]
    folder=vm/'fixtures'
    (folder/'bin').mkdir(parents=True,exist_ok=True)
    lib=folder/'usr/lib'
    lib.mkdir(parents=True,exist_ok=True)
    for name in ['direct','relay']: shutil.copy2(work/name,folder/'bin'/name)
    shutil.copy2(work/'dyld',lib/'dyld')
    shutil.copy2(work/stage,lib/'libStage.dylib')
    if leaf: shutil.copy2(work/leaf,lib/'libBolt.dylib')
    else: (lib/'libBolt.dylib').unlink(missing_ok=True)
    call('bash',vm/'tools/qemu-root.sh',vm/'root.img')
    root=(vm/'root.img').read_bytes()
    for name in ['direct','relay','dyld',stage]+([leaf] if leaf else []):
        require(root.count((work/name).read_bytes())==1,'Unexpected root contents '+name)
    call(sys.executable,'-B',vm/'package.py',vm)
    log=work/(label+'.log')
    call('bash',hak/'tools/bolt-test.sh','--until','CHAIN finished|panic\\(|a shell on the console',
         '--seconds','55','--log',log,vm/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI',cwd=lab)
    text=log.read_bytes().replace(b'\r',b'').decode(errors='replace')
    rows=re.findall(r'CHAIN (\w+)\nfork: child \d+ ran it and exited with (\d+)\n',text)
    require('panic(cpu' not in text and text.count('CHAIN finished')==1 and
            rows==list(zip(['direct','relay'],map(str,expected))),(label,rows,expected))
    print('PASS',label,rows,flush=True)

if __name__=='__main__':
    os.umask(0o077)
    prepare()
    for label in sys.argv[2:] or cases: test(label)
