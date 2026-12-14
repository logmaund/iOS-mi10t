"""One executable and one interpreter, changing only the library on each RAM disk."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import os, re, shutil, sys
from fixture import build as compile_fixture, here, need
sys.path[:0]=[str(here.parent/'arm64e'),str(here.parent/'pac-kernel')]
from run import build_root
from build import digest, kernel
from experiment import boot, package, CPUS

cases={'base':('libProbe2.dylib',57),'changed':('libProbe4.dylib',61),
       'missing':(None,111),'wrong':('libProbe6.dylib',114)}


def check(text,label):
    code=cases[label][1]
    text=text.replace('\r','')
    need('Darwin Kernel Version 12377.121.6:' in text and text.count('a shell on the console')==1
         and text.index('a shell on the console')>text.find('ARCH finished'),'Missing guest shell')
    for error in ('panic(','a64emu:','XNU returned','ROUNDTRIP-FAIL','pac: WARNING','Synchronous Exception'):
        need(error not in text,'Unexpected '+error)
    need(text.count('pac: ROUNDTRIP-OK')==1 and
         re.findall(r'pac: key check mismatches (\d+)',text)==['0'],'Loader checks')
    signed=re.findall(r'pac: keys made, ([0-9a-f]+) pointers signed, [0-9a-f]+ rebased, ([0-9a-f]+) skipped',text)
    need(len(signed)==1 and int(signed[0][0],16)>0 and int(signed[0][1],16)==0,'Kernel pointer checks')
    rows=[re.sub(r'^fork: child \d+ ','fork: child ',line) for line in text.splitlines()
          if line.startswith(('ARCH ','DYN ','fork: '))]
    expected=['ARCH probe','DYN format 12 verified']
    if code in (57,61):
        expected.append('DYN resolved original' if label=='base' else 'DYN resolved reordered')
        expected.append('DYN 10 binds 202 rebases read-only')
    expected.extend([f'fork: child ran it and exited with {code}','ARCH finished'])
    need(rows==expected,(label,rows))
    return code


def run(lab,labels):
    work=lab/'storage-lab/pac-kernel'
    out=work/'dynprobe/full'
    need(digest(work/'xnu'/kernel)==digest(work/'matrix/bolt.macho'),'Expected tested ARM64e kernel')
    compile_fixture(lab,out)
    def stage(bindir,call):
        shutil.copy2(out/'app',bindir/'probe')
    hashes={name:digest(out/name) for name in ('app','dyld','libProbe2.dylib','libProbe4.dylib','libProbe6.dylib')}
    results=[f'{key} SHA-256 {value}' for key,value in hashes.items()]
    for label in labels:
        lib,_=cases[label]
        files={'dyld':out/'dyld'}
        if lib:
            files['libProbe.dylib']=out/lib
        root=build_root(lab,out/label,['probe'],stage,libraries=files)
        for name,value in hashes.items():
            need(digest(out/name)==value,'Changed build '+name)
        for name in ('libProbe2.dylib','libProbe4.dylib','libProbe6.dylib'):
            need(root.read_bytes().count((out/name).read_bytes())==int(lib==name),'Wrong library on disk')
        efi=package(lab,work,'dyn212-'+label,root)
        before=digest(efi)
        results.append(f'{label} EFI SHA-256 {before}')
        def exercise(cpu):
            need(digest(efi)==before,'EFI changed')
            log=out/(label+'-'+cpu+'.log')
            observed=check(boot(lab,efi,cpu,log),label)
            return f'PASS {label} {cpu} exit {observed}'
        with ThreadPoolExecutor(max_workers=2) as pool:
            for result in pool.map(exercise,CPUS):
                results.append(result)
                print(result,flush=True)
    if list(labels)==list(cases):
        (out/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve(),sys.argv[2:] or cases)
