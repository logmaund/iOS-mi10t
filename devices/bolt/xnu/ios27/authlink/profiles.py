"""Read-only comparison of format 12 sites with Apple's dyld_info output."""
from collections import Counter
from pathlib import Path
import json
import re
import struct
import subprocess
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'userspace'))
from audit import cut, digest, imports, macho, need, u32, DYLD, LAUNCH


def decode(data):
    meta=macho(data)
    symbols=imports(data,meta)
    chains=cut(data,*meta['fixups'])
    start=u32(chains,4)
    segments=[]
    pos=32
    for _ in range(u32(data,16)):
        cmd,size=struct.unpack_from('<II',data,pos)
        if cmd==25:
            name=cut(data,pos+8,16).rstrip(b'\0')
            vm,span,offset,length=struct.unpack('<QQQQ',cut(data,pos+24,32))
            need(length<=span and offset+length<=len(data),'Segment extent')
            segments.append((name,vm,offset,length))
        pos+=size
    bases=[vm for name,vm,_,_ in segments if name==b'__TEXT']
    need(len(bases)==1 and u32(chains,start)==len(segments),'Segment count')
    base=bases[0]
    result={}
    for desc in meta['chains']:
        i=desc['segment']
        _,vm,fileoff,length=segments[i]
        cursor=start+u32(chains,start+4+4*i)
        _,page,fmt,relative,maximum,n=struct.unpack_from('<IHHQIH',chains,cursor)
        need((page,fmt,relative,maximum)==(16384,12,vm-base,0),'Expected format 12')
        for j in range(n):
            at=struct.unpack_from('<H',chains,cursor+22+2*j)[0]
            if at==0xffff:
                continue
            while True:
                offset=j*page+at
                need(at%8==0 and at+8<=page and offset+8<=length,'Out of page')
                raw=struct.unpack_from('<Q',data,fileoff+offset)[0]
                address=vm+offset
                if raw>>63:
                    bind=(raw>>62)&1
                    key=('IA','IB','DA','DB')[(raw>>49)&3]
                    profile=('bind' if bind else 'rebase',key,(raw>>48)&1,(raw>>32)&65535)
                    if bind:
                        index=raw&0xffffff
                        need((raw>>24)&255==0 and index<len(symbols),'Import index')
                        _,target,weak=symbols[index]
                    else:
                        target=base+(raw&0xffffffff)
                        weak=False
                    need(address not in result,'Duplicate authenticated site')
                    result[address]=(profile,target,weak)
                step=(raw>>51)&2047
                if not step:
                    break
                at+=8*step
    return result


def compare(path,section=None):
    sites=decode(path.read_bytes())
    text=subprocess.check_output(['/usr/bin/dyld_info','-fixups',path],text=True)
    selected=[]
    for line in text.splitlines():
        if ' auth-' not in line:
            continue
        fields=line.split()
        address=int(fields[2],16)
        match=re.search(r'\(div=0x([\da-fA-F]+) ad=([01]) key=(IA|DA)\)$',line)
        need(match and address in sites,'Unexpected auth metadata')
        div,ad,key=match.groups()
        profile=(fields[3].removeprefix('auth-'),key,int(ad),int(div,16))
        target=fields[4].split('/',1)[1] if profile[0]=='bind' else int(fields[4],16)
        need(sites.pop(address)==(profile,target,'[weak-import]' in line),'Site disagreement')
        if section is None or fields[1]==section:
            selected.append((address,profile))
    need(not sites and selected,'Missing authenticated sites')
    return [p for _,p in sorted(selected)]


def inventory(lab):
    manifest=lab/'ios-inputs/24A446/inspection/inventory.json'
    records=json.loads(manifest.read_text())['system']['programs']
    counts=Counter()
    for name,expected in ((DYLD,657),(LAUNCH,1298)):
        path=lab/'storage-lab/userspace/inspect'/name
        need(digest(path)==records[name]['sha256'],'Input changed')
        rows=compare(path)
        need(len(rows)==expected,name)
        counts.update(rows)
        print(name,len(rows),'authenticated sites verified')
    return counts


if __name__=='__main__':
    counts=inventory(Path(sys.argv[1]).resolve())
    print(len(counts),'profiles',sum(n for p,n in counts.items() if p[2]),'address-diverse sites')
