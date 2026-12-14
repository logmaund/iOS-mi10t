"""Check saved paired boots and write the detailed comparison outside the repository."""
import json, os, plistlib, sys
from collections import Counter
from pathlib import Path
from test_compat import check, paths, need, FIELDS, METRICS, RESULT
from catalog import corpus, extract, REQUIRED
from fixtures import exports
from verify_service import verify
from build import digest

CHANGES=(('ARM64 init','ARM64e init'),('missing paths 0058','missing paths 0057'),
         ('XML 0194','XML 0193'),('oversized 0082','oversized 0081'),
         ('binary opened 0638','binary opened 0637'),('binary label 0636','binary label 0635'),
         ('accepted 0000','accepted 0001'),('accepted 0005','accepted 0004'),
         ('DYN three classes registered','DYN missing classes'))


def classify(blob):
    if len(blob)>2048: return 'above 2 KiB'
    if blob.startswith(b'bplist00'):
        if int.from_bytes(blob[-24:-16],'big')>64: return 'above 64 objects'
        if len(plistlib.loads(blob))>=15: return 'large root dictionary'
        return 'binary label readable'
    return 'XML within size limit'


def verify_catalog(lab,work):
    data,report=corpus(lab,work)
    need((work/'build/catalog.dat').read_bytes()==data and
         (work/'vm/root.img').read_bytes().count(data)==1,'Configuration payload mismatch')
    index,files=extract(lab,work)
    for name,group in [('standalone',{k:b for k,b in files.items() if 'Label' in plistlib.loads(b)}),
                       ('index',{k:plistlib.dumps(j,fmt=plistlib.FMT_BINARY,sort_keys=False)
                                 for k,j in index.items()})]:
        levels={k:classify(b) for k,b in group.items()}
        counts=Counter(levels.values())
        binary=sum(b.startswith(b'bplist00') for b in group.values())
        labels=counts['binary label readable']
        expected=(len(group)-binary,binary,counts['above 2 KiB'],
                  labels+counts['large root dictionary'],labels)
        need(expected==METRICS[name][:-1],'Host and guest disagree on '+name)
        entry=report['catalog' if name=='index' else name]
        entry['limits']=dict(counts)
        entry['by_path']={}
        for path,blob in group.items():
            job=plistlib.loads(blob)
            entry['by_path'][path]=dict(reader_stage=levels[path],bytes=len(blob),
                missing_binary_policy_keys=sorted(REQUIRED-job.keys()),
                service_count=len(job.get('MachServices',{})),
                argument_count=len(job.get('ProgramArguments',[])),
                at_load=job.get('RunAtLoad'),keep_alive_form=type(job.get('KeepAlive')).__name__)
    return report


def runtime(lab,work):
    inputs=lab/'ios-inputs/24A446'
    manifest=json.loads((inputs/'manifest.json').read_text())
    identity={k:manifest[k] for k in ('product','version','build')}
    need(identity==dict(product='iPhone13,1',version='27.0.1',build='24A446'),'Restore build')
    inventory=json.loads((inputs/'inspection/inventory.json').read_text())['system']['programs']
    folder=lab/'storage-lab/userspace'
    audit=json.loads((folder/'audit.json').read_text())
    for program in ('sbin/launchd','usr/lib/dyld'):
        need(digest(folder/'inspect'/program)==inventory[program]['sha256'],'Changed '+program)
        meta=audit[program]
        need(meta['cpu_subtype']&0xffffff==2 and meta['chains'] and
             all(c['page_size']==16384 and c['pointer_format']==12 for c in meta['chains']),
             'Unexpected format')
    probe=(work/'vm/fixtures/bin/audit').read_bytes()
    need(all(path.encode()+b'\0' in probe for path in paths(lab)),'Path absent from probe')
    library=work/'build/base.dylib'
    symbols=set(exports(library))
    imports=audit['imports']
    providers=Counter(row['provider'] for row in imports)
    overlap={r['symbol'] for r in imports}&symbols
    need(len(imports)==len({r['symbol'] for r in imports})==705 and len(providers)==31 and
         sum(r['weak'] for r in imports)==1 and all(r['provider'] in audit['closure'] for r in imports),
         'Unexpected import table')
    need(len(overlap)==23 and overlap=={r['symbol'] for r in imports
                                      if r['library']=='/usr/lib/libobjc.A.dylib'},'Name overlap')
    for row in imports:
        row['project_libClasses_name_only']=row['symbol'] in overlap
    return dict(restore=identity,guest_library_sha256=digest(library),guest_exports=sorted(symbols),
                name_matches=len(overlap),providers=dict(providers.most_common()),
                guest_enoent=paths(lab),imports=imports,dyld=audit['usr/lib/dyld'],
                launchd=audit['sbin/launchd'],startup=audit['startup'])


def main(lab):
    work=lab/'storage-lab/pac-kernel/compat'
    verify(lab,'compat',['audit'],check,RESULT,CHANGES)
    report=runtime(lab,work)
    report['configuration']=verify_catalog(lab,work)
    report['boots']=[s for s in (work/'summary.log').read_text().splitlines() if s.startswith('PASS ')]
    report['verified_guest_counts']={k:dict(zip(FIELDS,v,strict=True)) for k,v in METRICS.items()}
    target=work/'comparison.json'
    target.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS iOS 24A446 inputs, 23/705 export names in project library, 0/729 policies accepted')
    print(target)


if __name__=='__main__':
    os.umask(0o077)
    main(Path(sys.argv[1]).resolve())
