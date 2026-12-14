"""Prepare local read-only inspection inputs for the Bolt iOS 27 profile.
Use only the three matched system images and device tree. No phone access.
"""
import hashlib, json, os, plistlib, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path

MANIFEST='f929ea00c7846fa2960d9b8bceeafcc0a93572daf3b595b1ce3cc9f481d3734f'
ARCHIVE_SHA256='ba3e8168d49cbb3bc4a9fc459ccc08fce078be4b3490a96529a8902cfe3cabb9'
IPSW='iPhone13,1_27.0.1_24A446_Restore.ipsw'
IMAGES={'OS':'system','Cryptex1,SystemOS':'cryptex-system','Cryptex1,AppOS':'cryptex-app'}

def digest(p):
    with p.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def unpack(source,member,dest):
    if dest.exists():
        raise FileExistsError(dest)
    with source.open(member) as f, dest.open('xb') as g:
        shutil.copyfileobj(f,g,4*1024**2)
    if dest.stat().st_size!=source.getinfo(member).file_size:
        raise ValueError(member)

def prepare(root,tool):
    os.umask(0o077)
    archive=root/IPSW
    hashes=(root/'restore.sha256').read_text().split()
    if hashes!=[ARCHIVE_SHA256,IPSW] or digest(archive)!=ARCHIVE_SHA256:
        raise ValueError('Restore file differs from the verified download')
    images=root/'images'
    images.mkdir(exist_ok=True)
    with zipfile.ZipFile(archive) as z:
        data=z.read('BuildManifest.plist')
        if hashlib.sha256(data).hexdigest()!=MANIFEST:
            raise ValueError('Expected 24A446 iPhone13,1 manifest')
        ids=[x['Manifest'] for x in plistlib.loads(data)['BuildIdentities']
             if x['Info']['DeviceClass'].lower()=='d52gap']
        for key,name in [('DeviceTree','DeviceTree'),*IMAGES.items()]:
            paths={item[key]['Info']['Path'] for item in ids}
            if len(paths)!=1:
                raise ValueError('Unexpected device identity')
            member=paths.pop()
            dest=images/(name+('.bin' if key=='DeviceTree' else '.dmg'))
            proof=dest.with_suffix('.json')
            if dest.exists() and proof.exists():
                saved=json.loads(proof.read_text())
                if saved['member']==member and digest(dest)==saved['sha256']:
                    print('Already verified',dest.name)
                    continue
            if dest.exists() or proof.exists():
                raise ValueError(f'Unverified existing output {dest}')
            print('Preparing',key,member,flush=True)
            with tempfile.TemporaryDirectory(dir=images) as tmp:
                src=Path(tmp)/Path(member).name
                unpack(z,member,src)
                if key=='DeviceTree':
                    result=Path(tmp)/dest.name
                    args=['img4','im4p','extract',src,'-o',result]
                elif src.suffix=='.aea':
                    result=src.with_suffix('')
                    args=['fw','aea',src,'-o',tmp]
                else:
                    result=src
                    args=[]
                if args:
                    with (images/(name+'.log')).open('wb') as log:
                        subprocess.run([tool,*args],cwd=tmp,stdout=log,stderr=subprocess.STDOUT,check=True)
                if not result.is_file() or result.stat().st_size<4096:
                    raise ValueError(f'Missing output for {key}')
                record={'member':member,'bytes':result.stat().st_size,'sha256':digest(result)}
                if key!='DeviceTree':
                    listing=images/(name+'.listing')
                    with listing.open('wb') as out:
                        subprocess.run(['7zz','l','-slt',result],stdout=out,check=True)
                result.rename(dest)
                proof.write_text(json.dumps(record,indent=2)+'\n')
                print('Verified',dest.name,record['bytes'],flush=True)

if __name__=='__main__':
    prepare(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
