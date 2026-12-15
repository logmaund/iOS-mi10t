"""Run the archived and experimental kernels with one unchanged QEMU test root."""
from pathlib import Path
import os, re, shutil, subprocess, sys
from build import digest, kernel, need, src

def replace(text,old,new):
    need(text.count(old)==1,'Check source for '+old)
    return text.replace(old,new)

def quiet_loader(path):
    # The upstream debug loader prints its temporary signing keys. Retain only
    # self-test outcomes, never the key material or signed diagnostic addresses.
    need(digest(path)=='7e80a0e579a58f261d154b1014a5f5470f64b541eb3baf0742d113e4a751488a','Review PAC logging')
    text=path.read_text()
    for prefix,replacement in [
        ('keys IA',''),
        ('SELFTEST IA',r'print("pac: %s\n", a == v ? "ROUNDTRIP-OK" : "ROUNDTRIP-FAIL");'),
        ('KEYMEM',r'print("pac: key check mismatches %d\n", (uint64_t)mism);')]:
        i=text.index('print("pac: '+prefix)
        end=text.index(';',i)+1
        text=text[:i]+replacement+text[end:]
    path.write_text(text)

def package(lab,work,name,root,*,virtio_disk=False):
    vm=work/name
    vm.mkdir(parents=True,exist_ok=True)
    for d in ('bin','hakios'):
        if not (vm/d).exists():
            (vm/d).symlink_to(lab/d)
        need((vm/d).resolve()==(lab/d).resolve(),d)
    original=lab/'known-good/usb-log-test10/payload/bolt.macho'
    image=original if name=='baseline' else work/'xnu'/kernel
    need(image.read_bytes()[8]==(0 if name=='baseline' else 2),'Kernel subtype')
    for source,dest in [(image,'bolt.macho'),(root,'root.img')]:
        need(not (vm/dest).is_symlink(),dest)
        shutil.copyfile(source,vm/dest)
        need(digest(vm/dest)==digest(source),dest)
    script=src/'package.py'
    need(digest(script)=='e9eddb0f9b8da835e84485a05bd9b660ef4d21f923aa92a97c556fdb1200a0d1','Review packaging')
    text=replace(script.read_text(),'here=Path(__file__).resolve().parent','here=Path('+repr(str(src))+')')
    text=replace(text,"for name in ['qemu','bolt']:","for name in ['qemu']:")
    if virtio_disk:
        text=replace(text,"gpu=0 ufs=0'","gpu=0 ufs=0 virtio_blk=1'")
    hook="shutil.copytree(src/'src',out/'src',dirs_exist_ok=True)"
    text=replace(text,hook,hook+"\nfrom experiment import quiet_loader\nquiet_loader(out/'src/pac.c')")
    (vm/'package.py').write_text(text)
    env=dict(os.environ,PYTHONPATH=str(Path(__file__).resolve().parent))
    subprocess.run([sys.executable,'-B',vm/'package.py',vm],cwd=vm,env=env,check=True)
    return vm/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'

def boot(lab,efi,cpu,log,*,memory=3072,disk=None,seconds=42,panel_socket=None):
    extra=[]
    if disk is not None:
        # bolt-test.sh assembles --disk in an unused devices array. Its
        # --qemu argument is forwarded to the actual standalone VM.
        need(disk.is_file() and not disk.is_symlink() and not re.search(r'[\s,]',str(disk)),
             'Expected a regular image with a QEMU-compatible path')
        extra=['--qemu',f'-global virtio-mmio.force-legacy=false -drive file={disk},format=raw,if=none,id=policy,readonly=on -device virtio-blk-device,drive=policy']
    if panel_socket:
        need(extra and not re.search(r'[\s,]',str(panel_socket)),'Expected local display socket')
        extra[-1]+=f' -qmp unix:{panel_socket},server=on,wait=off'
    log.unlink(missing_ok=True)
    subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until',r'panic\(|a shell on the console|XNU returned|ROUNDTRIP-FAIL',
                    '--seconds',str(seconds),'--log',log,*extra,efi],cwd=lab,check=True,timeout=seconds+33,
                   env=dict(os.environ,QEMU_CPU=cpu,QEMU_MEMORY=f'{memory}M',QEMU_ACCEL='tcg,tb-size=384'))
    return log.read_text(errors='replace').replace('\r','')

CPUS=('max','cortex-a710')

def check(text,mode):
    text=text.replace('\r','')
    need(mode in ('baseline','arm64e','matrix'),'Bad test mode')
    need('Darwin Kernel Version 12377.121.6:' in text and
         text.count('a shell on the console')==1 and
         text.find('ARCH finished')<text.index('a shell on the console'),'Missing guest shell')
    for error in ('panic(','a64emu:','XNU returned','ROUNDTRIP-FAIL','pac: WARNING','Synchronous Exception'):
        need(error not in text,'Unexpected '+error)
    rows=[re.sub(r'^fork: child \d+ ', 'fork: child ', line) for line in text.splitlines()
          if line.startswith(('ARCH ','AUTH ','fork: '))]
    if mode=='baseline':
        need('no __DATA,__pac_keys section' in text and 'pointers signed' not in text,'Expected ARM64 kernel')
        expected=['ARCH table','AUTH IA identical','AUTH DA identical','AUTH stopped before binding',
                  'fork: child ran it and exited with 74']
        result='identical IA/DA, stopped (74)'
    else:
        need(text.count('pac: ROUNDTRIP-OK')==1 and
             re.findall(r'pac: key check mismatches (\d+)',text)==['0'],'Loader checks')
        signed=re.findall(r'pac: keys made, ([0-9a-f]+) pointers signed, ([0-9a-f]+) rebased, ([0-9a-f]+) skipped',text)
        need(len(signed)==1 and int(signed[0][0],16)>0 and int(signed[0][2],16)==0,'Kernel pointer checks')
        expected=[]
        programs=[('table',57)] if mode=='arm64e' else [('first',57),('second',61)]
        for name,code in programs:
            expected.extend(['ARCH '+name,'AUTH IA distinct','AUTH DA distinct'])
            if mode=='matrix':
                expected.append('AUTH 205 profiles passed')
            expected.append(f'fork: child ran it and exited with {code}')
        result='distinct IA/DA, '+('seven slots (57)' if mode=='arm64e' else '205 profiles twice (57, 61)')
    need(rows==expected+['ARCH finished'],(mode,rows))
    return result

def run_pair(lab,work,mode,root):
    efi=package(lab,work,mode,root)
    from phone_pair import run_profiles
    before=digest(efi)
    results=[mode+' EFI '+before]
    results.extend(run_profiles(lab,efi,work,mode,CPUS,lambda text:check(text,mode)))
    return results

def compare(lab):
    work=lab/'storage-lab/pac-kernel'
    archive=lab/'known-good/usb-log-test10'
    subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=archive,check=True)
    root=lab/'storage-lab/authlink/vm/root.img'
    probe=root.parent/'fixtures/bin/table'
    need(root.read_bytes().count(probe.read_bytes())==1,'Missing original probe')
    before=digest(root)
    results=['RAM disk '+before,'Test program '+digest(probe)]
    for mode in ('baseline','arm64e'):
        need(digest(root)==before,'RAM disk changed')
        results.extend(run_pair(lab,work,mode,root))
        need(digest(work/mode/'root.img')==before,'Staged root changed')
    (work/'summary.log').write_text('\n'.join(results)+'\n')

if __name__=='__main__':
    os.umask(0o077)
    compare(Path(sys.argv[1]).resolve())
