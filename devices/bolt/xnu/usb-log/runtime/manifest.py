"""Read the pinned IPSW's directory and BuildManifest without downloading its images."""
from pathlib import Path
import hashlib, io, json, plistlib, re, subprocess, sys, tempfile, tomllib, zipfile

class RemoteZip(io.RawIOBase):
    def __init__(self,url):
        self.url=url
        self.pos=self.received=0
        headers=subprocess.check_output(['curl','-fsSI','--max-time','25',url]).decode()
        self.length=int(re.findall(r'(?im)^content-length: (\d+)',headers)[-1])
        self.etag=re.findall(r'(?im)^etag: ("[^"]+")',headers)[-1]
    def seekable(self): return True
    def tell(self): return self.pos
    def seek(self,offset,whence=0):
        pos=(0,self.pos,self.length)[whence]+offset
        if pos<0: raise OSError('Negative offset')
        self.pos=pos
        return pos
    def read(self,size=-1):
        left=self.length-self.pos
        n=left if size<0 else min(left,size)
        if n<=0: return b''
        if self.received+n>32*1024**2: raise ValueError('Metadata limit')
        end=self.pos+n-1
        with tempfile.TemporaryDirectory() as td:
            h=Path(td)/'response'
            chunk=subprocess.check_output(['curl','-fsS','--max-time','45','--max-filesize',str(n),
                '--range',f'{self.pos}-{end}','-H','If-Match: '+self.etag,'-D',h,self.url])
            if len(chunk)!=n or f'content-range: bytes {self.pos}-{end}/{self.length}' not in h.read_text().lower():
                raise ValueError('Expected exact byte range')
        self.received+=n
        self.pos+=n
        return chunk

def main(profile,out):
    spec=tomllib.loads(profile.read_text())
    pin=spec['ipsw']
    if (pin['product'],pin['version'],pin['build'],pin['device_class'])!=('iPhone13,1','27.0.1','24A446','d52gap'):
        raise ValueError('Unexpected input profile')
    if not re.fullmatch(r'https://updates\.cdn-apple\.com/[\w/-]+/iPhone13,1_27\.0\.1_24A446_Restore\.ipsw',pin['url']):
        raise ValueError('Unexpected source')
    stream=RemoteZip(pin['url'])
    with zipfile.ZipFile(stream) as z:
        if z.namelist().count('BuildManifest.plist')!=1 or z.getinfo('BuildManifest.plist').file_size>32*1024**2:
            raise ValueError('Unexpected build manifest')
        raw=z.read('BuildManifest.plist')
        info=plistlib.loads(raw)
        if info['ProductBuildVersion']!=pin['build'] or info['ProductVersion']!=pin['version'] or pin['product'] not in info['SupportedProductTypes']:
            raise ValueError('OS mismatch')
        chosen=[x for x in info['BuildIdentities'] if x['Info']['DeviceClass'].lower()==pin['device_class']
                and int(str(x['ApChipID']),0)==pin['chip_id'] and int(str(x['ApBoardID']),0)==pin['board_id']]
        if not chosen: raise ValueError('No matching device')
        record={k:pin[k] for k in ('version','product','build','device_class','url')}
        record.update(archive_bytes=stream.length,etag=stream.etag,manifest_sha256=hashlib.sha256(raw).hexdigest(),
                      xnu_revision=spec['os']['xnu_revision'],images={})
        for key in ['OS','Cryptex1,SystemOS','Cryptex1,AppOS']:
            names={x['Manifest'][key]['Info']['Path'] for x in chosen}
            if len(names)!=1: raise ValueError('Ambiguous image')
            f=z.getinfo(names.pop())
            record['images'][key]=dict(path=f.filename,bytes=f.file_size,compressed=f.compress_size)
    out.mkdir(mode=0o700,parents=True,exist_ok=True)
    (out/'BuildManifest.plist').write_bytes(raw)
    (out/'manifest.json').write_text(json.dumps(record,indent=2)+'\n')
    print('Received',stream.received,'bytes. Matched',len(chosen),'identities.')
    print(json.dumps(record,indent=2))

if __name__=='__main__':
    main(Path(sys.argv[1]),Path(sys.argv[2]))
