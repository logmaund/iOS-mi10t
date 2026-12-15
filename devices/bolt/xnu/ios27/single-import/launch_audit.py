"""Offline launch provenance. Never boot or modify a system interpreter."""
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

import constant
from paired_import import digest, need, check_profile, targets, MATRIX

DYLD = '/usr/lib/dyld'
SIGNED = 'ab9887ed96c9c08ad68d4c6a5c27e8289fb0c9e55ec3e134547292a1ec579608'


def read(path):
    return json.loads(path.read_bytes())


def identify(lab, path, command):
    subprocess.run(['/usr/bin/codesign','--verify','--strict',path],check=True)
    listing = subprocess.check_output([lab/'bin/llvm-otool','-l',path],text=True)
    names = re.findall(r'cmd LC_'+command+r'\s+cmdsize \d+\s+name (\S+)',listing)
    need(names==[DYLD],(path,names))
    magic,cpu,subtype,kind = struct.unpack_from('<4I',path.read_bytes())
    need(magic==0xfeedfacf and cpu==0x100000c and
         kind==(2 if command=='LOAD_DYLINKER' else 7),'Mach-O header')
    platform = subprocess.check_output(['/usr/bin/dyld_info','-platform',path],text=True)
    return dict(sha256=digest(path),command='LC_'+command,path=names[0],cpuSubtype=hex(subtype),
                platform=platform.splitlines()[-1].split(),localStrictSignature=True)


def roots(lab):
    sys.path.insert(0,str(lab/'hakios/tools/apfs'))
    import apfs
    storage = lab/'storage-lab'
    rows = {}
    for folder,_,names in os.walk(storage,followlinks=False):
        if 'root.img' not in names:
            continue
        f = Path(folder)/'root.img'
        need(f.resolve()==f and f.is_file(), 'Review root '+str(f))
        container = apfs.Container(str(f))
        try:
            vol = apfs.pick_volume(container,None)
            def identity(name):
                item = vol.lookup(name)
                if item is None:
                    return None
                need(item[1]==8, 'Review non-regular '+name+' in '+str(f))
                return hashlib.sha256(vol.inode(item[0]).contents()).hexdigest()
            rows[str(f.relative_to(storage))] = dict(dyld=identity(DYLD),
                witness=identity('/bin/witness'),init=identity('/sbin/launchd'))
        finally:
            container.close()
    return rows


def audit(lab):
    storage = lab/'storage-lab'
    p = storage/'pac-kernel'
    active = p/'paired-import-chains'
    prior = p/'paired-import-system-audit'
    ui = p/'apple-sb-animation-registry'
    diag = p/'paired-import-iphoneos.stage'
    saved = read(prior/'manifest.json')
    build = read(active/'manifest.json')
    need(saved['guest']==build['source'] and build['source'].startswith('05d1e6d')
         and saved['source'].startswith('de0df65'), 'Unexpected baseline')
    candidate = storage/'userspace/inspect/usr/lib/dyld'
    inventory = read(lab/'ios-inputs/24A446/inspection/inventory.json')['system']['programs'][DYLD[1:]]
    need(candidate.resolve()==candidate and digest(candidate)==inventory['sha256']==SIGNED
         and candidate.stat().st_size==inventory['bytes'], 'Restore identity')
    real = identify(lab,candidate,'ID_DYLINKER')
    client = identify(lab,diag/'fixture/witness','LOAD_DYLINKER')
    need(real['cpuSubtype']=='0x80000002' and client['cpuSubtype']=='0x0', 'Review target')
    index = roots(lab)
    guest = index['pac-kernel/paired-import-chains/swift/baseline/root.img']
    need(guest['witness']==client['sha256'] and guest['dyld']==build['config']['loader']
         ==digest(active/'constant/dyld') and guest['init'], 'Check the active Swift root')
    vm = active/'swift/vm/tools/qemu-init'
    need('fork /bin/witness' in (vm/'main.c').read_text() and
         'syscall6(SYS_execve, (long)argv[1]' in (vm/'processes.c').read_text(), 'Launch command')
    sources = {}
    for kernel in [lab/'xnu-12377-hakios',p/'xnu']:
        path = kernel/'bsd/kern/mach_loader.c'
        text = path.read_text()
        markers = ['case LC_LOAD_DYLINKER:', 'ret = load_dylinker(dlp,', '#define DEFAULT_DYLD_PATH "'+DYLD+'"',
                   'ret = get_macho_vnode(name, cputype,']
        sources[str(path)] = dict(sha256=digest(path),lines={s:text[:text.index(s)].count('\n')+1 for s in markers})
    matches = [k for k,v in index.items() if v['dyld']==SIGNED]
    holders = [k for k,v in index.items() if v['witness']==client['sha256']]
    # A matching digest establishes which retained output is present, even
    # for an ARM64e guest whose CPU subtype also matches the restore file.
    linked = {r['dyld'] for r in index.values() if r['dyld']}
    outputs = {}
    for parent, _, files in os.walk(storage,followlinks=False):
        if 'dyld' not in files:
            continue
        path = Path(parent)/'dyld'
        if not path.is_file() or path.is_symlink() or 'fixtures' in path.parts or 'inspect' in path.parts:
            continue
        sha = digest(path)
        if sha in linked:
            outputs.setdefault(sha,[]).append(str(path.relative_to(storage)))
    for names in outputs.values():
        names.sort()
    print('Distinct root interpreters',len(linked),'matched staged outputs',len(outputs))
    by_name = {phone.name:phone for phone,_ in targets(MATRIX['baseline'])}
    observed = []
    for row in saved['boots']:
        if row['case']!='swift':
            continue
        phone,cpu = row['profile'],row['cpu']
        image = active/'profiles/swift'/phone/'virtual.efi'
        root = active/'swift/baseline/root.img'
        log = prior/f'swift-{phone}-{cpu}.log'
        need(digest(image)==row['efi'] and digest(log)==row['log'] and
             digest(root)==build['required']['swift/baseline/root.img']['sha256'] and
             image.read_bytes().count(root.read_bytes())==1,'Saved boot identity')
        text = log.read_text()
        need(check_profile(text,by_name[phone])==row['ramMiB'] and
             constant.checked(text,'swift',build['plan'])==row['result'],'Saved boot result')
        observed.append(row)
    need(len(observed)==4,'Paired Swift evidence')
    ui_modes = {}
    for mode in ('baseline','experimental'):
        loader = ui/mode/'build/dyld'
        row = index['pac-kernel/apple-sb-animation-registry/'+mode+'/root.img']
        need(row['dyld']==digest(loader) and row['dyld']!=SIGNED, 'UI interpreter')
        ui_modes[mode]=row
    ui_runs=[]
    for mode,name,cpu,status in saved['ui']['boots']:
        rel = f'regressions/{mode}-{name}-{cpu}.log'
        log = prior/rel
        need(digest(log)==saved['required'][rel]['sha256'] and status=='PASS','Saved UI result')
        text=log.read_text()
        need('Swift table unresolved' in text and 'UIView initialization incomplete' in text and
             'no owned view' in text, 'Review UI checkpoint')
        ui_runs.append([mode,name,cpu,status])
    need(len(ui_runs)==8,'UI replay coverage')
    print('APFS roots',len(index),'with loader',sum(bool(r['dyld']) for r in index.values()),
          'with signed fixture',len(holders),'matching 24A446 dyld',len(matches))
    return dict(guestBuild=build['source'],savedReplay=saved['source'],inspectionOnly=True,
                appleInterpreter=real,fixture=client,rootIndex=index,appleMatches=matches,
                signedClientRoots=holders,matchingOutputs=outputs,kernelSourceReferences=sources,savedSwiftBoots=observed,
                uiInterpreters=ui_modes,savedUIBoots=ui_runs)


if __name__=='__main__':
    os.umask(0o077)
    lab,out = (Path(k).resolve() for k in sys.argv[1:])
    result = audit(lab)
    with (out/'launch.json').open('x') as stream:
        json.dump(result,stream,indent=1)
