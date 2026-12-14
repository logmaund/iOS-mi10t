"""Bounded read-only ivar inventory for build 24A446."""
import csv,json,struct
from frameworks import need
from inventory import audit

MUTATORS={'SBSAAbstractDictionaryBackedContextMutator','SBSAAbstractDictionaryBackedPreferencesMutator'}


def shape(name,types,offset,shift,width,start,end):
    need(name and shift<=3 and start<=offset<=end,'Ivar bounds')
    if types.startswith('b'):
        need(types[1:].isdigit() and offset<end and width,'Bitfield metadata')
        return 'bitfield'
    need(width<=end-offset and not offset% (1<<shift),'Ivar extent')
    if not width: return 'zero length'
    if not types: return 'no encoding'
    if types in ('q','Q','d','B'):
        need(width==(1 if types=='B' else 8),'Scalar width')
        return 'scalar'
    return 'metadata'


def index(cache,classes,writer=None):
    def unpack(addr,fmt):
        return struct.unpack(fmt,cache.read(addr,struct.calcsize(fmt)))
    def ptr(v):
        return cache.maps[0][0]+(v&0x3ffffffff) if v else 0
    def string(addr,limit):
        need(addr,'Missing ivar string')
        s,sep,_=cache.read(addr,limit).partition(b'\0')
        need(sep,'Unterminated ivar string')
        return s.decode()
    digest=audit.SEED
    owners=count=scalars=strong=bits=0
    if writer is not None:
        writer.writerow(('Class','Field','Encoding','Offset','Bytes','Alignment','Storage','Raw instance bytes'))
    for i,(_,cls,va,_,_,_,size,*_) in enumerate(classes,1):
        ro=ptr(unpack(int(va,16)+32,'<Q')[0])&~7
        start,end=unpack(ro+4,'<II')
        need(start<=end==int(size),'Instance size mismatch')
        address=ptr(unpack(ro+48,'<Q')[0])
        if not address: continue
        stride,n=unpack(address,'<II')
        need(stride==32 and 0<n<=1024,'Ivar list header')
        owners+=1
        names=set()
        data=cache.read(address+8,n*stride)
        for cell,label,typ,shift,width in struct.iter_unpack('<QQQII',data):
            need(ptr(cell) and not ptr(cell)%4,'Offset pointer')
            offset=unpack(ptr(cell),'<I')[0]
            name=string(ptr(label),128)
            types=string(ptr(typ),8192)
            need(name not in names,'Duplicate ivar')
            names.add(name)
            kind=shape(name,types,offset,shift,width,start,end)
            if cls in MUTATORS and name=='_mutatable':
                layout=ptr(unpack(ro+16,'<Q')[0])
                need(n==1 and types=='@' and start==offset==width==8 and end==16 and
                     not unpack(ro+56,'<Q')[0] and cache.read(layout,2)==b'\x01\0','Strong layout')
                kind='strong'
            count+=1
            scalars+=kind=='scalar'
            strong+=kind=='strong'
            bits+=kind=='bitfield'
            rec=struct.pack('<6Q',2*i,start,end,offset,shift,width)
            digest=audit.mix(digest,rec+name.encode()+b'\0'+types.encode()+b'\0')
            if writer is not None:
                writer.writerow((cls,name,types,offset,width,1<<shift,kind,end))
    return dict(owners=owners,count=count,scalars=scalars,strong=strong,bits=bits,digest=digest)


def lines(m):
    return ['LIBKERNEL ivars {count} records {owners} classes {bits} bitfields digest {digest}'.format(**m),
            'LIBKERNEL ivars {scalars} scalar layouts {strong} strong layouts, inherited offsets checked'.format(**m),
            'LIBKERNEL ivars six SpringBoard adapters, signed and unsigned words, three doubles and strong objects',
            'LIBKERNEL ivars super init, nil failure, bounds, replacement and weak cleanup passed']


def verify_ivars(lab,work,report):
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    with (work/'class-index.tsv').open(newline='') as f:
        classes=list(csv.reader(f,delimiter='\t'))[1:]
    with (work/'ivar-index.tsv').open('w',newline='') as f:
        actual=index(cache,classes,csv.writer(f,delimiter='\t',lineterminator='\n'))
    need(actual==report['ivars'],'Ivar catalog mismatch')
    write_browser(work)
    for args in [('', 'Q',8,3,8),('_x','d',4,3,8),('_x','Q',16,3,8),
                 ('_x','Q',8,4,8),('_x','B',8,0,2),('_x','q',8,3,4),
                 ('_x','b!',8,3,8),('_x','b1',16,3,8),('_x','Q',9,3,7)]:
        try: shape(*args,8,16)
        except ValueError: continue
        raise AssertionError(('Malformed ivar accepted',args))
    print('PASS ivar catalog and nine malformed field controls')


INITIALIZERS={
    'SBContinuitySessionSystemEvent':('initWithType:','@24@0:8q16'),
    'SBSwitcherAccessoryLayoutElement':('initWithType:','@24@0:8Q16'),
    'SBIdleTimerConfigurationDisablesTimerSetting':('initWithPrecedence:','@24@0:8Q16'),
    'SBDeviceMotionVector':('initWithX:y:z:','@40@0:8d16d24d32'),
    **{name:('initWithMutatableInstance:','@24@0:8@16') for name in MUTATORS},
}


def write_browser(work):
    from pathlib import Path
    def read(name):
        with (work/name).open(newline='') as stream:
            yield from csv.DictReader(stream,delimiter='\t')
    classes={r['Class']:[r['Class'],r['Superclass'],int(r['Instance bytes']),'',[]]
             for r in read('class-index.tsv')}
    for r in read('ivar-index.tsv'):
        classes[r['Class']][4].append([r['Field'],r['Encoding'],int(r['Offset']),int(r['Bytes']),r['Storage']])
    for r in read('lookup-index.tsv'):
        c=r['Class']
        if c in INITIALIZERS and r['Kind']=='-' and r['Selector']==INITIALIZERS[c][0]:
            need(r['Owner']==c and r['Normal source'].endswith('/SpringBoard.framework/SpringBoard')
                 and r['Normal encoding']==INITIALIZERS[c][1],'Unexpected initializer winner')
            classes[c][3]=r['Selector']
    need(all(classes[c][3] for c in INITIALIZERS),'Missing designated initializer')
    template=Path(__file__).with_name('ivar_browser.html').read_text(encoding='utf-8')
    need(template.count('__CATALOG__')==1,'Ivar browser template')
    data=json.dumps(list(classes.values()),separators=(',',':')).replace('<',r'\u003c')
    (work/'ivar-browser.html').write_text(template.replace('__CATALOG__',data),encoding='utf-8')
