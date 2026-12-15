"""Independent host comparison of the original signed input with the guest plan."""
import re
import struct
import subprocess
from paired_import import need, digest

WITNESS = '72613e925b770ef46578e83f6f9a4c3c2d76d8968223db64b39951cdda378c12'
CONTRACT = '502123e25dbf17d5121332e91011c6f76d41ef49d0780311a558dca12225789e'


def reference(folder):
    client = folder/'witness'
    contract = folder/'libWitnessContract.dylib'
    need(digest(client)==WITNESS and digest(contract)==CONTRACT, 'Original signed fixture required')
    def info(path, option):
        return subprocess.check_output(['/usr/bin/dyld_info',option,path],text=True)
    result = {}
    for f in (client,contract):
        subprocess.run(['/usr/bin/codesign','--verify','--strict',f],check=True)
        text = info(f,'-fixup_chains')
        need('6 (DYLD_CHAINED_PTR_64_OFFSET)' in text and '1 (DYLD_CHAINED_IMPORT)' in text,
             'Unexpected fixup format')
        result[f.name] = dict(sha256=digest(f),chains=text,details=info(f,'-fixup_chain_details'),
                              imports=info(f,'-imports'))
    imports = {}
    for index,name,source in re.findall(r'0x(\w+)\s+(\S+)\s+\(from (\w+)\)',result['witness']['imports']):
        imports[int(index,16)] = (name,source)
    need(set(imports)==set(range(15)), 'Expected 15 import records')
    paths = re.findall(r'\(from (\w+)\)',result[contract.name]['imports'])
    need(paths==['libswiftCore'], 'Check sibling provider')
    records = []
    payload = bytearray()
    for line in result['witness']['details'].splitlines():
        if 'raw:' not in line:
            continue
        m = re.search(r'^\s*0x(\w+):.*\s(bind|rebase):.*(bindOrdinal|target): 0x(\w+)',line)
        need(m is not None,line)
        slot,value = int(m[1],16),int(m[4],16)
        lib = 0
        name = None
        if m[2]=='bind':
            name,source = imports[value]
            lib = {'libWitnessContract':1,'libswiftCore':3}[source]
        payload.extend(struct.pack('<III',slot,lib,value))
        if name:
            payload.extend(name.encode('ascii')+bytes(1))
        records.append(dict(offset=slot,kind=m[2],libraryOrdinal=lib,symbol=name,value=value))
    need(len(records)==18 and [r['value'] for r in records if r['kind']=='rebase']==[0x4850,0x486c],
         'Check planned slots')
    checksum = 2166136261
    for b in payload:
        checksum = ((checksum ^ b)*16777619)&0xffffffff
    result.update(records=records, line=f'CHAIN offset64 plan {checksum:08x}')
    return result
