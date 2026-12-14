"""Negative controls on copies in memory. No changes to staged images."""
import json, os, sys
from pathlib import Path
import audit, check

def reject(call,*args,**kwargs):
    try:
        call(*args,**kwargs)
    except ValueError:
        return
    raise AssertionError('Unexpected acceptance')

def main(lab):
    out=lab/'storage-lab'
    dev=out/'userspace'
    data=(dev/'inspect'/audit.LAUNCH).read_bytes()
    header=audit.macho(data)
    report=json.loads((dev/'audit.json').read_text())
    log=(out/'stick-userspace.log').read_text(errors='replace')
    check.verify(log,report,guest=True)
    for off,replacement in [(0,b'\0'*4),(36,b'\0'*4)]:
        altered=bytearray(data)
        altered[off:off+len(replacement)]=replacement
        reject(audit.macho,altered)
    commands=header['fixups'][0]
    entry=commands+audit.u32(data,commands+8)
    for off,value in [(commands+20,9),(entry,0),(entry,0xfffffe01)]:
        altered=bytearray(data)
        altered[off:off+4]=value.to_bytes(4,'little')
        reject(audit.imports,altered,header)
    reject(audit.lookup,b'\x80','_test')
    reject(audit.lookup,b'\0\1bad','_test')
    for marker in ['DSC begin','DSC end','DSC direct 103','DSC sites /mnt/usr/lib/dyld','3006449947074960934',str(check.ROUTE_DIGEST)]:
        reject(check.verify,log.replace(marker,'changed'),report,guest=True)
    reference=[]
    audit.site_counts(dev/'inspect'/audit.LAUNCH,reference)
    audit.verify_bindings(report['bindings'],report['imports'],reference)
    reject(audit.verify_bindings,report['bindings'],report['imports'],reference[:-1])
    reject(audit.verify_bindings,report['bindings'],report['imports'],reference[::-1])
    first=report['bindings'][0]
    for changed in [[705,first[1]],[first[0],1-first[1]],[(first[0]+1)%705,first[1]]]:
        report['bindings'][0]=changed
        reject(check.verify,log,report,guest=True)
    report['bindings'][0]=first
    route=next(row['route'] for row in report['imports'] if len(row['route'])==2)
    original=route[0]
    for changed in [['S',original[1]],['L','wrong-library']]:
        route[0]=changed
        reject(check.verify,log,report,guest=True)
    route[0]=original
    check.verify(log,report,guest=True)
    report['imports'][0]['provider']='different'
    reject(check.verify,log,report,guest=True)
    print('PASS 21 controls for metadata, guest logs, binding routes and providers')

if __name__=='__main__':
    os.umask(0o077)
    main(Path(sys.argv[1]).resolve())
