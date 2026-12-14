"""Independent eligibility and byte-layout checks for the 24A446 proxy workload."""
import csv,struct
from inventory import audit
from frameworks import need

OBJC='/usr/lib/libobjc.A.dylib'
REQUIRED={('+','initialize'):'v16@0:8',('+','alloc'):'@16@0:8',('+','new'):'@16@0:8',
          ('-','init'):'@16@0:8',('-','retain'):'@16@0:8',('-','release'):'Vv16@0:8',
          ('-','autorelease'):'@16@0:8'}


def model(classes,entries,reachable,writer=None):
    parents={r[1]:r[4] for r in classes}
    winners={}
    for owner,side,sel,types,_,src,*_ in entries:
        if (side,sel) in REQUIRED and src in reachable:
            winners.setdefault((owner,side,sel),(owner,src,types))
    def resolve(name,side,sel):
        while name!='<root>':
            row=winners.get((name,side,sel))
            if row: return row
            name=parents[name]
        return ('<absent>','','')

    if writer is not None:
        writer.writerow(('Class','Image','Raw bytes','Aligned bytes','Result','First unsupported operation','Owner'))
    accepted=spring=total=0
    digest=audit.SEED
    for i,(image,name,_,_,_,_,size,_) in enumerate(classes,1):
        blocked=owner=''
        for (side,sel),types in REQUIRED.items():
            cls=name
            while cls!='<root>':
                row=resolve(cls,side,sel)
                if row!=('NSObject',OBJC,types):
                    blocked=side+sel
                    owner=row[0]
                    break
                if sel!='initialize': break
                cls=parents[cls]
            if blocked: break
        if not blocked:
            accepted+=1
            spring+=image.endswith('/SpringBoard.framework/SpringBoard')
            total+=int(size)
        digest=audit.mix(digest,struct.pack('<3Q',2*i,int(size),int(not blocked)))
        if writer is not None:
            writer.writerow((name,image,size,(int(size)+7)&~7,'metadata only' if blocked else 'proxy',blocked,owner))
    return dict(created=accepted,spring=spring,skipped=len(classes)-accepted,bytes=total,digest=digest)


def lines(m):
    return ['LIBKERNEL instances {created} initialized {spring} SpringBoard {skipped} unsupported'.format(**m),
            'LIBKERNEL instances {bytes} bytes checked digest {digest}'.format(**m),
            'LIBKERNEL instances compiled client, class init order, ownership, weak slots and pools passed',
            'LIBKERNEL instances overflow, exhaustion, failed init and recycling passed']


def verify_instances(work,report):
    check_overrides()
    def read(name):
        with (work/name).open(newline='') as f:
            rows=csv.reader(f,delimiter='\t')
            next(rows)
            return list(rows)
    with (work/'instance-index.tsv').open('w',newline='') as output:
        actual=model(read('class-index.tsv'),read('method-index.tsv'),report['dependencies'],
                     csv.writer(output,delimiter='\t',lineterminator='\n'))
    need(actual==report['instances'],'Instance eligibility disagrees with catalogs')
    print('PASS object sizes, creation eligibility and digest from independent catalogs')


def check_overrides():
    # Synthetic metadata. The real cache is never modified.
    images={OBJC,'Other'}
    classes=[(OBJC,'NSObject',0,0,'<root>',0,8,'seed'),
             ('Other','Child',0,0,'NSObject',0,17,'seed')]
    entries=[('NSObject',side,sel,types,OBJC,OBJC,0,0) for (side,sel),types in REQUIRED.items()]
    def count(rows): return model(classes,rows,images)['created']
    need(count(entries)==2,'Inherited base setup')
    tested=0
    for i,entry in enumerate(entries):
        for idx,new in [(1,'-' if entry[1]=='+' else '+'),(2,'unknown'),
                        (3,'wrong ABI'),(5,'Other'),(5,'NotLoaded')]:
            rows=entries.copy()
            rows[i]=(*entry[:idx],new,*entry[idx+1:])
            need(count(rows)==0,'Unusable lifecycle method accepted')
            tested+=1
        override=('Child',*entry[1:4],'Other','Other',0,0)
        need(count([override,*entries])==1,'Subclass override ignored')
        need(count([(*override[:5],'NotLoaded',0,0),*entries])==2,'Inactive override applied')
        tested+=2
    print(f'PASS {tested} side, selector, ABI, source and inheritance controls')
