"""Run the same static ARM64 jobs on the archived and experimental XNU kernels."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import lzma, os, re, shutil, struct, subprocess, sys

here=Path(__file__).resolve().parent
sys.path[:0]=[str(here.parent/'arm64e'),str(here.parent/'pac-kernel')]
from run import build_root
from build import digest, kernel, need, src
from experiment import package, boot

PROGRAMS=('workers','short')
MATRIX={'baseline':('max','cortex-a55'),'experimental':('max','cortex-a710')}


def inspect(tools,path):
    def read(tool,*args):
        return subprocess.check_output([tools/tool,*args,path],text=True)
    data=path.read_bytes()
    need(struct.unpack_from('<4I',data)==(0xfeedfacf,0x100000c,0,2),'Require standalone ARM64')
    headers=read('llvm-otool','-l')
    need('LC_UNIXTHREAD' in headers and 'LC_LOAD_DYLIB' not in headers and
         'LC_LOAD_DYLINKER' not in headers and not read('llvm-nm','-u').strip(),'Unexpected dependencies')
    symbols={n:int(a,16) for a,n in re.findall(r'^([0-9a-f]+) \w (\S+)$',read('llvm-nm','-n'),re.M)}
    sections={}
    for name,addr,size,off in re.findall(r'sectname (\w+)\s+segname \w+\s+addr (0x\w+)\s+size (0x\w+)\s+offset (\d+)',headers):
        sections[name]=(int(addr,16),int(size,16),int(off))
    start,length,offset=sections['__thread_vars']
    need(length==48 and sections['__thread_data']==(start+48,24,offset+48) and
         sections['__thread_bss'][:2]==(start+72,1),'Descriptor layout')
    resolver=symbols['__tlv_bootstrap']
    need(data[offset:offset+48]==struct.pack('<6Q',resolver,0,0,resolver,0,24),'Two TLV descriptors')
    need(data[offset+48:offset+72]==struct.pack('<Q4I',0,0x574f524b,0,0,0),'TLS template')
    listing=read('llvm-objdump','-d')
    for symbol in ('_objc_sync_enter','_objc_sync_exit','__tlv_atexit','_record_destroyed'):
        need(re.search(r'\bbl?\s+0x[0-9a-f]+ <'+symbol+'>',listing),symbol)
    return offset


def build(lab,work):
    tools=lab/'bin'
    def compile_jobs(bindir,call):
        flags=[tools/'clang','-target','arm64-apple-ios16.5','-ffreestanding','-O2','-fno-builtin',
               '-fno-stack-protector','-fno-exceptions','-fvisibility=hidden','-Wall','-Wextra','-Werror']
        call(*flags,'-std=c++17','-fno-rtti','-c',here/'storage.cpp','-o','storage.o')
        call(*flags,'-I',lab/'hakios/tools/qemu-init','-c',here/'runtime.c','-o','runtime.o')
        for program in PROGRAMS:
            options=['-DDROP_UPDATE'] if program=='short' else []
            call(*flags,'-fno-objc-exceptions',*options,'-c',here/'client.m','-o','client.o')
            call('/usr/bin/ld','-static','-arch','arm64','-platform_version','ios','16.5','16.5',
                 '-e','_start','runtime.o','storage.o','client.o','-o',bindir/program)
            (bindir/program).chmod(0o700)
            inspect(tools,bindir/program)
    return build_root(lab,work,PROGRAMS,compile_jobs)


def check(text,name,programs=PROGRAMS):
    text=text.replace('\r','')
    need(sum(line.startswith('Darwin Kernel Version 12377.121.6:') for line in text.splitlines())==1 and
         text.count('a shell on the console')==1 and
         text.index('a shell on the console')>text.find('ARCH finished'),'Guest completion')
    for error in ('panic(', 'a64emu:', 'XNU returned', 'ROUNDTRIP-FAIL', 'pac: WARNING', 'Synchronous Exception'):
        need(error not in text,'Unexpected '+error)
    if name=='experimental':
        need(text.count('pac: ROUNDTRIP-OK')==1 and 'pac: key check mismatches 0' in text and
             re.search(r'pac: keys made, [1-9a-f][0-9a-f]* pointers signed, [0-9a-f]+ rebased, 0 skipped',text),
             'Experimental kernel checks')
    else:
        need('pointers signed' not in text and 'no __DATA,__pac_keys section' in text,'Archived kernel checks')
    rows=[re.sub(r'^fork: child \d+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','WORK ','fork: '))]
    expected=[]
    for program in programs:
        expected.extend(['ARCH '+program,'WORK two workers per wave 128 jobs four thread lifetimes',
                         'WORK four lazy TLS allocations four destructors all pages reclaimed',
                         'WORK recursive entry independent locks foreign unlock rejected early return'])
        if program=='short':
            expected.extend(['WORK rejected short count 1023','fork: child ran it and exited with 119'])
        else:
            expected.extend(['WORK 1024 synchronized increments','fork: child ran it and exited with 0'])
    need(rows==expected+['ARCH finished'],(name,rows))


def removable(lab,work):
    # Stage the passing program only, using the pre-existing removable-media
    # loader. The archived kernel and both programs remain unchanged on disk.
    binary=work/'vm/fixtures/bin/workers'
    def stage(bindir,call):
        shutil.copy2(binary,bindir/'workers')
    root=build_root(lab,work/'media',['workers'],stage)
    vm=root.parent
    need((work/'vm/fixtures/bin/short').read_bytes() not in root.read_bytes(),'Negative test on media')
    (vm/'lz').mkdir(exist_ok=True)
    for row in (src/'decoder.sha256').read_text().splitlines():
        sha,component=row.split()
        original=lab/'lz'/component
        need(digest(original)==sha,'Local decoder source')
        shutil.copyfile(original,vm/'lz'/component)
    for tool in ('package.py','compress.py'):
        subprocess.run([sys.executable,'-B',src/tool,vm],cwd=vm,check=True)
    stream=(vm/'standalone/ram.lzma').read_bytes()
    raw=lzma.decompress(stream)
    archived=lab/'known-good/usb-log-test10/payload/bolt.macho'
    need(raw==(vm/'standalone/ram.bin').read_bytes() and raw.count(archived.read_bytes())==1 and
         raw.count(root.read_bytes())==1,'Packed RAM payload')
    files={model:vm/'packed'/model/'EFI/BOOT/BOOTAA64.EFI' for model in ('bolt','qemu')}
    for model,efi in files.items():
        data=efi.read_bytes()
        need(data.count(stream)==1 and (b'Razer display or timer mismatch' in data)==(model=='bolt'),
             'Packed board identity')
    def exercise(model):
        log=work/f'media-{model}.log'
        if model=='qemu':
            check(boot(lab,files[model],'cortex-a55',log),'baseline',['workers'])
        else:
            log.unlink(missing_ok=True)
            subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until','Razer display or timer mismatch',
                            '--seconds','45','--log',log,files[model]],cwd=lab,check=True,timeout=70,
                           env=dict(os.environ,QEMU_CPU='cortex-a55',QEMU_MEMORY='3072M'))
            text=log.read_text(errors='replace')
            need('STOP: Razer display or timer mismatch' in text and 'Starting XNU' not in text and
                 'Darwin Kernel Version' not in text,'Razer loader must decline virtual hardware')
        return f'PASS packed {model} SHA-256 {digest(files[model])}'
    with ThreadPoolExecutor(max_workers=2) as pool: return list(pool.map(exercise,files))


def run(lab):
    work=lab/'storage-lab/pac-kernel/workers'
    root=build(lab,work)
    tree=lab/'storage-lab/pac-kernel/xnu'
    if not (work/'xnu').exists(): (work/'xnu').symlink_to(tree)
    need((work/'xnu').resolve()==tree.resolve(),'Kernel tree')
    results=[f'{program} SHA-256 {digest(work/"vm/fixtures/bin"/program)}' for program in PROGRAMS]
    results.append('root SHA-256 '+digest(root))
    for name,cpus in MATRIX.items():
        efi=package(lab,work,name,root)
        source=lab/'known-good/usb-log-test10/payload/bolt.macho' if name=='baseline' else tree/kernel
        before=digest(efi)
        need(digest(source)==digest(work/name/'bolt.macho') and
             efi.read_bytes().count(root.read_bytes())==1,'Guest identity')
        results.extend([f'{name} kernel SHA-256 {digest(source)}',f'{name} EFI SHA-256 {before}'])
        def exercise(cpu):
            text=boot(lab,efi,cpu,work/f'{name}-{cpu}.log')
            check(text,name)
            need(before==digest(efi),'Changed EFI')
            return f'PASS {name} {cpu} workers exit 0 short exit 119'
        with ThreadPoolExecutor(max_workers=2) as pool:
            for row in pool.map(exercise,cpus):
                results.append(row)
                print(row,flush=True)
    for row in removable(lab,work):
        results.append(row)
        print(row,flush=True)
    (work/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve())
