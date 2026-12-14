"""Resume Apple's pinned public restore archive and check it against the saved manifest."""
from pathlib import Path
import hashlib, json, os, shutil, subprocess, sys, zipfile
from stage import ARCHIVE_SHA256, MANIFEST, IPSW, digest

URL='https://updates.cdn-apple.com/2026FallFCS/d1cd8e9c-7afc-42aa-99d4-dda92b9fe9db/'+IPSW
SIZE=11127327896

def fetch(root):
    os.umask(0o077)
    manifest=(root/'BuildManifest.plist').read_bytes()
    if hashlib.sha256(manifest).hexdigest()!=MANIFEST:
        raise ValueError('Restore manifest does not match the development profile')
    spec=json.loads((root/'manifest.json').read_text())
    if spec['url']!=URL or spec['archive_bytes']!=SIZE or spec['etag']!='"0b746bd1203c5f6b286bc3226a8703e8-1326"':
        raise ValueError('Unexpected Apple download metadata')
    dest=root/IPSW
    partial=root/(IPSW+'.part')
    candidate=dest if dest.exists() else partial
    if candidate==partial:
        remaining=SIZE-(partial.stat().st_size if partial.exists() else 0)
        if remaining>0:
            if shutil.disk_usage(root).free<remaining+10*1024**3:
                raise ValueError('Low storage for the local download')
            subprocess.run(['curl','-fsS','--retry','4','--retry-delay','3','--connect-timeout','18',
                            '--speed-limit','16384','--speed-time','70','--continue-at','-',
                            '-H','If-Match: '+spec['etag'],'-o',partial,URL],check=True)
    if candidate.stat().st_size!=SIZE:
        raise ValueError('Unexpected archive length')
    with zipfile.ZipFile(candidate) as z:
        if z.read('BuildManifest.plist')!=manifest:
            raise ValueError('Manifest mismatch')
        for item in spec['images'].values():
            if z.getinfo(item['path']).file_size!=item['bytes']:
                raise ValueError('Wrong image size')
        bad=z.testzip()
        if bad is not None: raise ValueError('CRC failure for '+bad)
    proof=root/'restore.sha256'
    sha=digest(candidate)
    if sha!=ARCHIVE_SHA256:
        raise ValueError('Archive differs from the original 24A446 download')
    if proof.exists() and proof.read_text().split()!=[sha,IPSW]:
        raise ValueError('Different archive than the local record')
    if candidate!=dest: candidate.rename(dest)
    proof.write_text(sha+'  '+IPSW+'\n')
    print('Verified archive and manifest',sha)

if __name__=='__main__':
    fetch(Path(sys.argv[1]).resolve())
