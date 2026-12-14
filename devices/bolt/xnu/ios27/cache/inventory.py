"""Reference reads against the local 24A446 extraction. No executable mappings."""
from collections import Counter, deque
from pathlib import Path
import json, subprocess, sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'userspace'))
import audit
from audit import need, digest, mix, SEED

SB='System/Library/CoreServices/SpringBoard.app/SpringBoard'
SB_SHA='85dfb1b386ee009dfc0b7eb914c66aa7646d062254d18881a99647b55d7ffaee'
DISK_SHA='aed6e91c32dec9663dbec8870557e3dda11dd445c91dce8ef5d89f9a1a296d30'


def inputs(lab,work):
    images=lab/'ios-inputs/24A446/images'
    disk=images/'cryptex-system.dmg'
    need(disk.is_file() and not disk.is_symlink() and digest(disk)==DISK_SHA,'Changed cache disk')
    private=work/'private'
    private.mkdir(exist_ok=True,parents=True)
    sb=private/SB
    if not sb.exists():
        subprocess.run(['7zz','x','-spd','-y',images/'system.dmg',SB],cwd=private,check=True)
    need(not sb.is_symlink() and digest(sb)==SB_SHA,'Unexpected launcher')
    sb.chmod(0o400)
    return disk,sb


def inventory(lab,work):
    disk,sb=inputs(lab,work)
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    sample=audit.mapping_probe(cache)
    need(sample==dict(size=5934891008,pages=283,digest=355335801797105856),'Cache sample')
    data=sb.read_bytes()
    main=audit.macho(data)
    imports=audit.imports(data,main)
    roots=[k for k,mode in main['dependencies'] if mode=='load']
    need(main['entry']=='LC_MAIN' and main['kind']==2 and len(roots)==len(main['dependencies'])==4
         and imports==[(roots[0],'_SBSystemAppMain',False)],'Launcher changed')
    framework,entry,_=imports[0]
    need(cache.route(framework,entry,set())==[],'Missing direct framework export')
    trie=cache.trie(framework)
    h=SEED
    size=0
    for name,addr in cache.images.items():
        head=cache.read(addr,32)
        n=audit.u32(head,20)
        need(n<=1024**2,'Header size')
        commands=cache.read(addr,32+n)
        h=mix(mix(h,name.encode()+b'\0'),commands)
        size+=len(commands)
    todo=deque(roots)
    seen={}
    modes=Counter()
    missing=Counter()
    order=SEED
    while todo:
        name=todo.popleft()
        if name in seen: continue
        meta=cache.image(name)
        seen[name]=len(meta['dependencies'])
        order=mix(order,name.encode()+b'\0')
        for child,mode in meta['dependencies']:
            modes[mode]+=1
            if child in cache.images: todo.append(child)
            else:
                need(mode=='weak','Missing required dependency '+child)
                missing[child]+=1
    need(len(seen)==1856 and seen[framework]==258 and sum(missing.values())==21,
         'Review dependency graph')
    rows=['DSC mounted 24A446 read only',
          'DSC private bytes {size} pages {pages} digest {digest}'.format(**sample),
          f'DSC images {len(cache.images)} header bytes {size} digest {h}',
          f'DSC SpringBoard dependencies {seen[framework]} export {entry} trie digest {mix(SEED,trie)}',
          f'DSC reachable {len(seen)} edges {sum(modes.values())} absent weak {sum(missing.values())} order {order}',
          'DSC unmapped 103','DSC end']
    report=dict(launcher_sha256=SB_SHA,cache_disk_sha256=DISK_SHA,roots=roots,entry=entry,
                mappings=len(cache.maps),files=len(cache.files),sample=sample,headers=len(cache.images),
                header_bytes=size,edges=dict(modes),missing_weak=dict(missing),dependencies=seen,rows=rows)
    return disk,report


def launch_header(report):
    return ('static const char *const roots[]={'+','.join(map(json.dumps,report['roots']))+'};\n'
            'static const char entry_name[]='+json.dumps(report['entry'])+';\n')
