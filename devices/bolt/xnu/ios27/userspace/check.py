"""Compare all ordered launchd import/provider decisions on the host and inside XNU."""
from pathlib import Path
import json, os, subprocess, sys
import audit
from audit import need
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'storage'))
import bootcheck

def fingerprint(rows):
    h=14695981039346656037
    for row in rows:
        for field in [row['library'],row['symbol'],row['provider'],'weak' if row['weak'] else 'strong']:
            for c in field.encode()+b'\0':
                h=((h^c)*1099511628211)&((1<<64)-1)
    return h

ROUTE_DIGEST=8703350795840793667

def binding_fingerprint(report):
    h=14695981039346656037
    for index,auth in report['bindings']:
        need(0<=index<len(report['imports']) and auth in (0,1),'Binding entry')
        route=report['imports'][index]['route']
        data=index.to_bytes(2,'little')+bytes([auth])
        data+=''.join(step for step,_ in route).encode()+b'\0'
        for _,library in route:
            data+=library.encode()+b'\0'
        for c in data:
            h=((h^c)*1099511628211)&((1<<64)-1)
    return h


def verify(text,report,guest=False):
    expected=fingerprint(report['imports'])
    need(expected==3006449947074960934,'Unexpected provider list')
    paths=binding_fingerprint(report)
    need(paths==ROUTE_DIGEST and len(report['bindings'])==1024,'Unexpected binding routes')
    mapping=report['mapping_probe']
    need(mapping==dict(size=5934891008,pages=283,digest=355335801797105856),'Unexpected cache sample')
    startup=report['startup']
    counts=tuple(startup[k] for k in ('with_offsets','offsets','classes','categories','digest'))
    need(counts==(6,14,70,0,7598684392163396425),'Unexpected startup tables')
    plan=report['plan']
    order=plan['order']
    digest=audit.mix(audit.SEED,b''.join(name.encode()+b'\0' for name in order))
    need(sorted(order)==report['closure'] and digest==2217183419250303345,'Startup traversal mismatch')
    need(plan['deferred']==57 and plan['back_edges']==[
        ['/usr/lib/system/libsystem_trace.dylib','/usr/lib/system/libsystem_asl.dylib']],
        'Unexpected dependency cycle')
    prefix='/mnt/' if guest else ''
    def sites(name):
        counts=report[name]['sites']
        values=[counts.get(k,0) for k in ['rebase','bind','auth-rebase','auth-bind']]
        return 'DSC sites '+prefix+name+' '+' '.join(map(str,values))
    lines=['DSC begin','DSC private bytes {size} pages {pages} digest {digest}'.format(**mapping),
           'DSC 78 files 103 mappings',sites(audit.DYLD),sites(audit.LAUNCH),
           'DSC dyld and launchd headers OK',
           'DSC closure 56 weak edges outside 1',
           'DSC init images {} offsets {} objc classes {} categories {} digest {}'.format(*counts),
           'DSC direct 103 reexport 602',
           'DSC ordered digest '+str(expected),'DSC binding routes 1024 digest '+str(paths),
           'DSC back edge '+' -> '.join(plan['back_edges'][0]),
           'DSC plan 56 deferred 57 back edges 1 digest '+str(digest),
           'DSC unmapped 103','DSC end']
    actual=[s for s in text.splitlines() if s.startswith('DSC ')]
    need(actual==lines,'Resolver mismatch: '+repr(actual))

def main(lab):
    out=lab/'storage-lab'
    dev=out/'userspace'
    audit.audit(lab)
    report=json.loads((dev/'audit.json').read_text())
    exe=dev/'resolve'
    subprocess.run(['clang','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-DLOCAL_AUDIT',
                    here/'resolver.c','-o',exe],check=True)
    host=subprocess.check_output([exe],cwd=dev/'inspect',text=True)
    (dev/'host.log').write_text(host)
    verify(host,report)
    print('PASS Mac resolver')
    bootcheck.test(out,'userspace',probe=here/'resolver.c')
    verify((out/'stick-userspace.log').read_text(errors='replace'),report,guest=True)
    print('PASS 103 private mappings, 283 sampled pages, 14 initializer targets, 70 class list entries')
    print('PASS 56 libraries visited once, 57 upward edges deferred, one dependency cycle recorded')
    print('PASS XNU and host agree on 705 imports and 1024 binding routes')

if __name__=='__main__':
    os.umask(0o077)
    main(Path(sys.argv[1]).resolve())
