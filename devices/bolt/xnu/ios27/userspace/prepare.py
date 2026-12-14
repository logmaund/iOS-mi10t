"""Stage private read-only 24A446 inspection files from the verified local APFS images."""
import json, os, shutil, subprocess, sys, tempfile
from pathlib import Path
from audit import CACHE, LAUNCH, DYLD, need, digest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'storage'))
from disk import PARTS

def prepare(lab):
    root=lab/'ios-inputs/24A446'
    tools=root.parent/'tools'
    out=lab/'storage-lab/userspace'
    out.mkdir(parents=True,exist_ok=True)
    dest=out/'inspect'
    inventory=json.loads((root/'inspection/inventory.json').read_text())
    caches={k:v for k,v in inventory['cryptex-system']['cache'].items()
            if k.startswith(CACHE) and not k.endswith('.atlas')}
    need(len(caches)==79,'Unexpected cache inventory')
    def validate(folder):
        for name in [DYLD,LAUNCH]:
            path=folder/name
            need(path.is_file() and not path.is_symlink() and
                 digest(path)==inventory['system']['programs'][name]['sha256'],name)
        for name,size in caches.items():
            path=folder/name
            need(path.is_file() and not path.is_symlink() and path.stat().st_size==size,name)
    if not dest.exists():
        need(shutil.disk_usage(out).free>12*1024**3,'Additional workspace required')
        with tempfile.TemporaryDirectory(dir=out) as td:
            scratch=Path(td)/'stage'
            scratch.mkdir()
            for _,kind,n,sha in PARTS[:2]:
                src=root/'images'/(kind+'.dmg')
                need(src.is_file() and not src.is_symlink() and src.stat().st_size==n and digest(src)==sha,kind)
                names=[DYLD,LAUNCH] if kind=='system' else [CACHE,CACHE+'.??*','-x!'+CACHE+'.atlas*']
                log=out/(kind+'-extract.log')
                with log.open('wb') as stream:
                    proc=subprocess.run(['7zz','x','-y',src,*names],cwd=scratch,stdout=stream,stderr=subprocess.STDOUT)
                errors=[s for s in log.read_text(errors='replace').splitlines() if s.startswith('ERROR:')]
                if proc.returncode:
                    need(errors and all(s.startswith('ERROR: Unsupported Method : '+CACHE+'.') for s in errors),log)
            for name in caches:
                path=scratch/name
                if Path(str(path)+':com.apple.decmpfs').exists():
                    subprocess.run([tools/'unzbm',path],check=True)
            validate(scratch)
            for name in [DYLD,LAUNCH,*caches]: (scratch/name).chmod(0o400)
            scratch.rename(dest)
    need(not dest.is_symlink(),'Expected a private directory')
    validate(dest)
    # A second reader independently indexes all libraries. Only names/addresses and UUID are needed.
    with tempfile.TemporaryDirectory(dir=out) as td:
        reference=Path(td)/'ipsw.json'
        with reference.open('wb') as f:
            subprocess.run([tools/'ipsw','dyld','info','--dylibs','--json',dest/CACHE],stdout=f,check=True)
        data=json.loads(reference.read_text())
        need(len(data['dylibs'])==4684,'Wrong index length')
        reference.write_text(json.dumps(dict(uuid=data['uuid'],dylibs=data['dylibs'])))
        reference.replace(out/'ipsw.json')
    print('PASS verified startup images and staged independent cache index')

if __name__=='__main__':
    os.umask(0o077)
    prepare(Path(sys.argv[1]).resolve())
