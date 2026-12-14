"""Negative controls on copies in memory. No changes to staged images."""
import json, os, sys
from pathlib import Path
import audit, check

rejected=0

def reject(call,*args,**kwargs):
    global rejected
    try:
        call(*args,**kwargs)
    except ValueError:
        rejected+=1
        return
    raise AssertionError('Unexpected acceptance')

def startup_controls(dev):
    # Overlay selected fields on in-memory copies of one real library.
    cache=audit.Cache(dev/'inspect',json.loads((dev/'ipsw.json').read_text()))
    library='/usr/lib/libSystem.B.dylib'
    base=cache.images[library]
    read=cache.read
    commands=read(base+32,audit.u32(read(base,32),20))
    section=commands.index(b'__init_offsets\0')
    segment=0
    while segment+audit.u32(commands,segment+4)<=section:
        segment+=audit.u32(commands,segment+4)
    audit.need(audit.u32(commands,segment)==25,'Missing segment')
    table=int.from_bytes(commands[section+32:section+40],'little')
    audit.need(audit.startup_probe(cache,[library])['offsets']==1,'Initializer fixture')
    for addr,word in [(base+32+segment,0x11),(base+32+segment,0x1a),
                      (base+32+segment+60,3),(base+32+section+64,9),
                      (base+32+section+40,3),(table,0),(table,0xffffffff)]:
        def overlay(start,size):
            data=bytearray(read(start,size))
            if start<=addr and addr+4<=start+size:
                data[addr-start:addr-start+4]=word.to_bytes(4,'little')
            return bytes(data)
        cache.read=overlay
        reject(audit.startup_probe,cache,[library])

def main(lab):
    out=lab/'storage-lab'
    dev=out/'userspace'
    startup_controls(dev)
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
    for marker in ['DSC private bytes','pages 283','355335801797105856','DSC unmapped 103',
                   'offsets 14','objc classes 70','7598684392163396425','DSC back edge',
                   'deferred 57','2217183419250303345']:
        reject(check.verify,log.replace(marker,'changed'),report,guest=True)
    page=audit.PAGE
    for count,wanted in [(1,[0]),(2,[0,1]),(3,[0,1,2]),(10,[0,5,9])]:
        audit.need(audit.sample_pages(page,count*page,0)==wanted,'Wrong sample positions')
    for args in [(0,0,0),(1,page,0),(0,page+1,0),(0,page,1),(0,page,2**32),
                 (2**64-page,page,0)]:
        reject(audit.sample_pages,*args)
    for offset in [0,17,32,2**64]:
        reject(audit.startup_target,4096,offset,(4112,4128))
    for offset in [16,28]:
        audit.need(audit.startup_target(4096,offset,(4112,4128))==4096+offset,'Target bounds')
    graph={'a':[('b','load'),('c','upward')],'b':[('a','load'),('d','weak')],
           'c':[('b','reexport')]}
    plan=audit.dependency_plan(['a','c','a'],graph)
    audit.need(plan==dict(order=['b','a','c'],back_edges=[('b','a')],deferred=1),'Cycle walk')
    reject(audit.dependency_plan,['a'],graph)
    reject(audit.dependency_plan,['a'],{'a':[('b','load')]})
    for section,key,value in [('plan','order',report['plan']['order'][::-1]),
                              ('plan','back_edges',[]),('plan','deferred',0),
                              ('mapping_probe','digest',0),('startup','digest',0)]:
        original=report[section][key]
        report[section][key]=value
        reject(check.verify,log,report,guest=True)
        report[section][key]=original
    check.verify(log,report,guest=True)
    report['imports'][0]['provider']='different'
    reject(check.verify,log,report,guest=True)
    print('PASS',rejected,'negative controls, page selection, target boundaries and cycle handling')

if __name__=='__main__':
    os.umask(0o077)
    main(Path(sys.argv[1]).resolve())
