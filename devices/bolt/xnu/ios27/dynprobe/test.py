"""One executable and one interpreter, changing only the library on each RAM disk."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse, os, re, shutil, sys
from fixture import build as compile_fixture, here, need
sys.path[:0]=[str(here.parent/'arm64e'),str(here.parent/'pac-kernel')]
from run import build_root
from build import digest, kernel
from experiment import boot, package, CPUS

def scenarios(suite):
    if suite=='cleanup':
        import class_probe
        return class_probe.cleanup_scenarios()
    if suite=='tls':
        import class_probe
        return class_probe.tls_scenarios()
    if suite=='threads':
        import class_probe
        return class_probe.thread_scenarios()
    if suite=='pools':
        import class_probe
        return class_probe.pool_scenarios()
    if suite=='objects':
        import class_probe
        return class_probe.object_scenarios()
    if suite=='objc':
        import class_probe
        return class_probe.scenarios()
    if suite=='startup':
        import startup
        return startup.scenarios()
    if suite=='relay':
        import relay
        return relay.scenarios()
    return {'base':({'libProbe.dylib':'libProbe2.dylib'},57,[]),
            'changed':({'libProbe.dylib':'libProbe4.dylib'},61,[]),
            'missing':({},111,[]),
            'wrong':({'libProbe.dylib':'libProbe6.dylib'},114,[])}


def paths(work,suite):
    if suite=='cleanup': return work/'cleanup/full','cleanup212-'
    if suite=='tls': return work/'tls/full','tls212-'
    if suite=='threads': return work/'threads/full','threads212-'
    if suite=='pools': return work/'pools/full','pools212-'
    if suite=='objects': return work/'objects/full','objects212-'
    if suite=='objc': return work/'objc/full','objc212-'
    if suite=='startup': return work/'startup/full','startup212-'
    return (work/'relay/full','relay212-') if suite else (work/'dynprobe/full','dyn212-')


def check(text,label,suite=None):
    _,code,steps=scenarios(suite)[label]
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
    if suite=='cleanup' and label=='race':
        counts=[re.fullmatch(r'DYN unordered promoted ([0-9]{3}) nil ([0-9]{3})',row) for row in rows]
        indices=[i for i,match in enumerate(counts) if match]
        need(len(indices)==1,'Expected one pair of weak load counts')
        index=indices[0]
        need(sum(map(int,counts[index].groups()))==128,'Unbalanced weak loads')
        rows[index]='DYN 128 unordered weak loads and final releases'
    expected=['ARCH probe','DYN format 12 verified',*steps]
    if suite not in ('startup','objc','objects','pools','threads','tls','cleanup') and code in (57,61):
        expected.append('DYN resolved original' if label=='base' else 'DYN resolved reordered')
        expected.append('DYN 10 binds 202 rebases read-only')
    expected.extend([f'fork: child ran it and exited with {code}','ARCH finished'])
    need(rows==expected,(label,rows))
    return code


def run(lab,labels,suite):
    work=lab/'storage-lab/pac-kernel'
    out,prefix=paths(work,suite)
    cases=scenarios(suite)
    labels=labels or list(cases)
    need(all(label in cases for label in labels),'Unknown test case')
    need(digest(work/'xnu'/kernel)==digest(work/'matrix/bolt.macho'),'Expected tested ARM64e kernel')
    compile_fixture(lab,out,via_relay=suite=='relay',initializers=suite=='startup',classes=suite=='objc',
                    objects=suite=='objects',pools=suite=='pools',threads=suite=='threads',tls=suite=='tls',
                    cleanup=suite=='cleanup')
    def stage(bindir,call):
        shutil.copy2(out/'app',bindir/'probe')
    providers=sorted({name for files,_,_ in cases.values() for name in files.values()})
    hashes={name:digest(out/name) for name in ['app','dyld',*providers]}
    results=[f'{key} SHA-256 {value}' for key,value in hashes.items()]
    for label in labels:
        libraries=cases[label][0]
        files={'dyld':out/'dyld',**{dst:out/name for dst,name in libraries.items()}}
        root=build_root(lab,out/label,['probe'],stage,libraries=files)
        for name,value in hashes.items():
            need(digest(out/name)==value,'Changed build '+name)
        contents=root.read_bytes()
        for name in providers:
            need(contents.count((out/name).read_bytes())==int(name in libraries.values()),'Wrong library on disk')
        efi=package(lab,work,prefix+label,root)
        before=digest(efi)
        results.append(f'{label} EFI SHA-256 {before}')
        def exercise(cpu):
            need(digest(efi)==before,'EFI changed')
            log=out/(label+'-'+cpu+'.log')
            observed=check(boot(lab,efi,cpu,log),label,suite)
            return f'PASS {label} {cpu} exit {observed}'
        with ThreadPoolExecutor(max_workers=2) as pool:
            for result in pool.map(exercise,CPUS):
                results.append(result)
                print(result,flush=True)
    if list(labels)==list(cases):
        (out/'summary.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    parser=argparse.ArgumentParser()
    modes=parser.add_mutually_exclusive_group()
    for mode in ('relay','startup','objc','objects','pools','threads','tls','cleanup'):
        modes.add_argument('--'+mode,action='store_const',dest='suite',const=mode)
    parser.add_argument('lab',type=Path)
    parser.add_argument('cases',nargs='*')
    args=parser.parse_args()
    run(args.lab.resolve(),args.cases,args.suite)
