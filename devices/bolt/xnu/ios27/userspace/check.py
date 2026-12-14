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

def verify(text,report,guest=False):
    expected=fingerprint(report['imports'])
    need(expected==3006449947074960934,'Unexpected provider list')
    prefix='/mnt/' if guest else ''
    def sites(name):
        counts=report[name]['sites']
        values=[counts.get(k,0) for k in ['rebase','bind','auth-rebase','auth-bind']]
        return 'DSC sites '+prefix+name+' '+' '.join(map(str,values))
    lines=['DSC begin','DSC 78 files 103 mappings',sites(audit.DYLD),sites(audit.LAUNCH),
           'DSC dyld and launchd headers OK',
           'DSC closure 56 weak edges outside 1','DSC direct 103 reexport 602',
           'DSC ordered digest '+str(expected),'DSC end']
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
    print('PASS XNU and host agree on 705 imports')

if __name__=='__main__':
    os.umask(0o077)
    main(Path(sys.argv[1]).resolve())
