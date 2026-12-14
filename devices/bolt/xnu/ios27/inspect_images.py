"""Inventory firmware dependencies without executing the Apple programs."""
from pathlib import Path
import json, os, plistlib, re, subprocess, sys, tempfile
from stage import digest

def entries(listing):
    current={}
    with listing.open(errors='replace') as f:
        for line in f:
            if line=='\n':
                if 'Path' in current:
                    yield current
                current={}
            elif ' = ' in line:
                k,v=line.rstrip('\n').split(' = ',1)
                current[k]=v
    if 'Path' in current: yield current

def inspect(lab):
    os.umask(0o077)
    root=lab/'ios-inputs/24A446'
    images=root/'images'
    probe=root/'inspection'
    probe.mkdir(exist_ok=True)
    tools=root.parent/'tools'
    meta={}
    for kind in ('system','cryptex-system','cryptex-app'):
        verified=json.loads((images/(kind+'.json')).read_text())
        image=images/(kind+'.dmg')
        if image.stat().st_size!=verified['bytes']:
            raise ValueError('Incomplete image')
        wanted=['sbin/launchd','usr/lib/dyld','usr/bin/true','usr/bin/false',
                'System/Library/CoreServices/SystemVersion.plist',
                'System/Library/CoreServices/SpringBoard.app/SpringBoard',
                'Applications/Setup.app/Setup']
        selection=[]
        cache={}
        for row in entries(images/(kind+'.listing')):
            name=row['Path']
            if name in wanted or name.split(':com.apple.')[0] in wanted:
                selection.append(name)
            if re.fullmatch(r'(?:System/Library/Caches/com\.apple\.dyld/)?dyld_shared_cache_arm64e(?:\.\w+)*',name):
                cache[name]=int(row['Size'])
        meta[kind]={'cache':cache,'programs':{}}
        print(kind,len(cache),'cache files, bytes',sum(cache.values()),'selected',selection[:10],flush=True)
        if not selection: continue
        with tempfile.TemporaryDirectory(dir=root) as td:
            folder=Path(td)
            log=probe/(kind+'.log')
            with log.open('wb') as f:
                result=subprocess.run(['7zz','x','-y','-spd',image,*selection],cwd=folder,stdout=f,stderr=subprocess.STDOUT)
            if result.returncode and 'Unsupported Method' not in log.read_text(errors='replace'):
                raise RuntimeError(log)
            for name in wanted:
                if name not in selection: continue
                file=folder/name
                if file.is_symlink() or not file.is_file(): raise ValueError(name)
                if Path(str(file)+':com.apple.decmpfs').exists():
                    subprocess.run([tools/'unzbm',file],check=True)
                if file.stat().st_size==0: raise ValueError(name)
                record=dict(bytes=file.stat().st_size,sha256=digest(file))
                meta[kind]['programs'][name]=record
                if name.endswith('.plist'):
                    p=plistlib.loads(file.read_bytes())
                    record['version']=p['ProductVersion']
                    record['build']=p['ProductBuildVersion']
                    if (record['version'],record['build'])!=('27.0.1','24A446'):
                        raise ValueError('OS version mismatch')
                else:
                    def otool(option):
                        return subprocess.check_output([lab/'bin/llvm-otool',option,file],text=True)
                    record['headers']=otool('-hv').splitlines()[1:]
                    record['libraries']=[l.strip().split(' (compatibility')[0] for l in otool('-L').splitlines() if l.startswith('\t')]
                    commands=otool('-l')
                    record['commands']=sorted(set(re.findall(r'^\s*cmd (LC_\w+)',commands,re.M)))
                    record['interpreter']=re.findall(r'^\s*name (/usr/lib/dyld) ',commands,re.M)
                print(name,record.get('headers',record.get('version')),len(record.get('libraries',[])),'linked libraries',flush=True)
    (probe/'inventory.json').write_text(json.dumps(meta,indent=2)+'\n')

if __name__=='__main__':
    inspect(Path(sys.argv[1]).resolve())
