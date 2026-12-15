"""Read the retained APFS namespace and the separate UI cache inventory."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

import constant
from chain_reference import reference
from paired_import import digest, need
from swift_dependency_audit import CORE, read_source

SYSTEM = '/usr/lib/libSystem.B.dylib'
SOURCE = '05d1e6d4a0c1cee7e9bc2cfa20bfa298eaa8f4f8'
SDK = Path('/Applications/Xcode.app/Contents/Developer/Platforms/iPhoneOS.platform/'
           'Developer/SDKs/iPhoneOS26.5.sdk/usr/lib')
HERE = Path(__file__).resolve().parent


def loads(lab, path):
    text = subprocess.check_output([lab/'bin/llvm-otool','-l',path],text=True)
    found = []
    for index, body in re.findall(r'Load command (\d+)\n(.*?)(?=Load command |\Z)',text,re.S):
        cmd = re.search(r'\bcmd (LC_\S+)', body)
        need(cmd, 'Missing command')
        if cmd[1]=='LC_LOAD_DYLIB':
            found.append([int(index),re.search(r'\bname (\S+) \(offset',body)[1]])
    return found


def inspect(lab):
    sys.path.insert(0,str(lab/'hakios/tools/apfs'))
    import apfs
    parent = lab/'storage-lab/pac-kernel'
    guest = parent/'paired-import-chains'
    manifest = json.loads((guest/'manifest.json').read_bytes())
    need(manifest['source']==SOURCE and 'BOLT_WITNESS_RPATH' in manifest['config']['flags']
         and 'BOLT_OFFSET_CHAIN' in manifest['config']['flags']
         and 'PAIRED_LAYOUT' not in manifest['config']['flags'], 'Unexpected guest')
    parser = 'devices/bolt/xnu/usb-log/multi/linker.c'
    pinned = subprocess.check_output(['git','show',SOURCE+':'+parser],cwd=HERE)
    need(pinned==(HERE/'../../usb-log/multi/linker.c').read_bytes(), 'Loader source changed')
    image = guest/'swift/baseline/root.img'
    need(digest(image)==manifest['required']['swift/baseline/root.img']['sha256'], 'Root changed')
    namespace = {}
    a = apfs.Container(str(image))
    try:
        v = apfs.pick_volume(a,None)
        for path,_,fid,kind in apfs.walk(v,apfs.ROOT_DIR_INO_NUM):
            need(kind in (4,8) and path not in namespace, 'Check guest tree')
            if kind==8:
                namespace[path]=hashlib.sha256(v.inode(fid).contents()).hexdigest()
    finally:
        a.close()
    fixture = parent/'paired-import-iphoneos.stage/fixture'
    proof = reference(fixture)
    sibling = constant.iphoneos.LIB
    need(set(namespace)=={'/usr/lib/dyld','/sbin/launchd','/etc/motd','/bin/witness','/bin/'+sibling}
         and namespace['/usr/lib/dyld']==manifest['config']['loader']==digest(guest/'constant/dyld')
         and all(namespace['/bin/'+name]==proof[name]['sha256'] for name in ('witness',sibling)),
         'Review executable namespace')
    edges = loads(lab,fixture/'witness')
    secondary = loads(lab,fixture/sibling)
    need(edges==[[15,'@rpath/'+sibling],[16,SYSTEM],[17,CORE]] and
         [name for _,name in secondary]==[SYSTEM,CORE], 'Changed library commands')
    need({r['libraryOrdinal'] for r in proof['records'] if r['kind']=='bind'}=={1,3},
         'Unexpected direct binding')
    need(not loads(lab,guest/'constant/dyld'), 'Unexpected interpreter provider')
    cache = read_source(lab,{},'Separate UI system inventory').cache
    images = {name:cache.image(name) for name in (SYSTEM,CORE)}
    for name,m in images.items():
        need(m['id']==name and m['cpu_subtype']==0x80000002, 'Check cache identity')
    system = images[SYSTEM]['dependencies']
    need(len(system)==36 and all(k=='reexport' for _,k in system), 'Check reexports')
    need((SYSTEM,'load') in images[CORE]['dependencies'], 'Swift Core requirement')
    need(cache.route(CORE,'_swift_getWitnessTable',set())==[], 'Check Swift export')
    stub = SDK/'libSystem.B.tbd'
    need(stub.read_bytes().startswith(b'--- !tapi-tbd') and SYSTEM in stub.read_text() and
         not (SDK/'libSystem.B.dylib').exists(), 'Review SDK input')
    return dict(guest=SOURCE,loaderSourceSHA256=hashlib.sha256(pinned).hexdigest(),
                root=digest(image),rootFiles=namespace,client=edges,contract=secondary,
                guestPlan=proof['line'],directClientBindingOrdinals=[1,3],
                parserStop='LC_LOAD_DYLIB 16 outside project namespace before load(APP)',
                resolution='No file open, cache lookup or provider signature decision for libSystem',
                separateUIFileMetadata=images,sdkStub=str(stub),sdkStubSHA256=digest(stub))


if __name__=='__main__':
    os.umask(0o077)
    lab, out = (Path(x).resolve() for x in sys.argv[1:])
    result = inspect(lab)
    with (out/'source.json').open('x') as f:
        json.dump(result,f,indent=1)
    print(result['parserStop'],result['resolution'])
