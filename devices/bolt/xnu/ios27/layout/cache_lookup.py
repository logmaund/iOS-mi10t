"""Independent dictionary model of 24A446 dispatch over reachable images."""
import csv,json,struct
from pathlib import Path
from inventory import audit
from frameworks import need
from method_index import inspect_methods


class Rows(list):
    writerow=list.append


def reference_lookup(cache,report,instances=False,ivars=False,properties=False):
    classes,entries=Rows(),Rows()
    report['methods']=inspect_methods(cache,report['roots'][0],output=(classes,entries))
    if instances:
        from instance_model import model
        report['instances']=model(classes,entries,report['dependencies'])
    if ivars:
        from ivar_index import index
        report['ivars']=index(cache,classes)
    if properties:
        from property_index import scan
        report['properties']=scan(cache,classes,entries,report)
    return resolve(classes,entries,report['dependencies'])


def resolve(classes,entries,reachable,writer=None):
    ids={r[1]:2*i for i,r in enumerate(classes,1)}
    need(len(ids)==len(classes),'Duplicate dispatch class')
    parents={}
    for owner,name,_,_,base,*_ in classes:
        need(owner in reachable,'Class outside dependency graph')
        k=ids[name]
        parents[k]=0 if base=='<root>' else ids[base]
        parents[k+1]=parents[k]+1 if parents[k] else k
    for start in parents:
        seen=set()
        k=start
        while k:
            need(k not in seen,'Dispatch superclass cycle')
            seen.add(k)
            k=parents[k]
    choices={}
    active=0
    for row in entries:
        name,side,sel,_,_,src,*_=row
        key=ids[name]+(side=='+'),sel
        choices.setdefault(key,[])
        if src in reachable: active+=1
        choices[key].append(row)
    winners={}
    conflicts=filtered=0
    for key,rows in choices.items():
        eligible=[r for r in rows if r[5] in reachable]
        if eligible:
            winners[key]=eligible[0]
            conflicts+=len(eligible)>1
            filtered+=eligible[0]!=rows[0]
    h=audit.SEED
    counts=[0,0,0]
    def query(start,sel):
        nonlocal h
        k=start
        while k and (k,sel) not in winners: k=parents[k]
        row=winners.get((k,sel))
        counts[0 if not k else 1 if k==start else 2]+=1
        table,index=(int(row[6],16),int(row[7])) if row else (0,0)
        h=audit.mix(h,struct.pack('<4Q',start,k,table,index))
        return row
    for name,side,sel,*_ in entries:
        k=ids[name]+(side=='+')
        query(k,sel)
        query(parents[k],sel)
    for k in parents:
        query(k,'class')
        query(k,'description')
    if writer is not None:
        writer.writerow(('Class','Kind','Selector','Lists','Eligible','Owner','Normal source',
                         'Normal encoding','Super owner','Super source','Decision'))
        def find(k,sel):
            while k and (k,sel) not in winners: k=parents[k]
            return winners.get((k,sel),['']*8)
        for (k,sel),rows in choices.items():
            hit=find(k,sel)
            sup=find(parents[k],sel)
            n=sum(r[5] in reachable for r in rows)
            decision=('inherited' if hit[0] else 'absent') if not n else (
                'first eligible' if n>1 else 'skipped earlier' if hit!=rows[0] else 'single')
            writer.writerow((*rows[0][:3],len(rows),n,hit[0],hit[5],hit[3],sup[0],sup[5],decision))
    return dict(active=active,keys=len(winners),conflicts=conflicts,filtered=filtered,
                misses=counts[0],direct=counts[1],inherited=counts[2],digest=h)


def verify_lookup(work,report):
    def read(name):
        with (work/name).open(newline='') as stream:
            rows=csv.reader(stream,delimiter='\t')
            next(rows)
            return list(rows)
    classes=read('class-index.tsv')
    entries=read('method-index.tsv')
    with (work/'lookup-index.tsv').open('w',newline='') as f:
        actual=resolve(classes,entries,report['dependencies'],
                       csv.writer(f,delimiter='\t',lineterminator='\n'))
    need(actual==report['lookup'],'Catalog lookup disagreement')
    write_trace(work,classes,entries,report['dependencies'])
    controls()
    print('PASS selector decisions and inherited lookup from TSV catalogs')


def lookup_lines(m):
    return ['LIBKERNEL lookup {active} eligible {keys} winners {conflicts} conflicts {filtered} skipped first'.format(**m),
            'LIBKERNEL lookup {direct} direct {inherited} inherited {misses} misses digest {digest}'.format(**m),
            'LIBKERNEL lookup proxy sends, category override, super, class and metadata-only checks passed']


def write_trace(work,classes,entries,reachable):
    ids={r[1]:i for i,r in enumerate(classes)}
    names=[[r[1],ids.get(r[4])] for r in classes]
    sources={}
    data=[]
    for name,side,sel,types,_,source,table,entry in entries:
        image=sources.setdefault(source,len(sources))
        data.append([2*ids[name]+(side=='+'),sel,types,image,table,int(entry)])
    images=[[s,s in reachable] for s in sources]
    template=Path(__file__).with_name('lookup_browser.html').read_text(encoding='utf-8')
    need(template.count('__CATALOG__')==1,'Lookup template')
    payload=json.dumps([names,images,data],separators=(',',':')).replace('<',r'\u003c')
    (work/'lookup-browser.html').write_text(template.replace('__CATALOG__',payload),encoding='utf-8')


def controls():
    # Exercise list precedence with a different set of eligible images.
    classes=[('base','Root',0,0,'<root>'),('base','Child',0,0,'Root')]
    def row(name,kind,source,number):
        return name,kind,'probe','B16@0:8','base',source,hex(number*16),0
    entries=[row('Root','-','base',1),row('Child','-','catA',2),
             row('Child','-','catB',3),row('Child','+','catC',4)]
    def test(active,expect,conflicts,filtered):
        out=Rows()
        result=resolve(classes,entries,{'base',*active},out)
        need([r[6] for r in out[1:]]==expect,'Image eligibility')
        need(out[2][9]=='base' and out[3][9]=='base','Parent and root metaclass fallback')
        need((result['conflicts'],result['filtered'])==(conflicts,filtered),'List competition')
    test([],['base','base','base'],0,0)
    test(['catB'],['base','catB','base'],0,1)
    test(['catB','catA','catC'],['base','catA','catC'],1,0)
    entries[1],entries[2]=entries[2],entries[1]
    test(['catA','catB'],['base','catB','base'],1,0)
    for bad in [classes+classes,classes[:1]+[('base','Child',0,0,'Child')],
                classes[:1]+[('missing','Child',0,0,'Root')]]:
        try: resolve(bad,entries,{'base'})
        except ValueError: continue
        raise AssertionError('Malformed lookup graph accepted')
    print('PASS four image and ordering cases, three rejected class graphs')
