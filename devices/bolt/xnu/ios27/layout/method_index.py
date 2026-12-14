"""Read Objective-C ancestry and compact method tables in the pinned 24A446 cache."""
import csv,json,struct
from cache_classes import scan,class_list
from inventory import audit
from frameworks import need

DIRECT=0xffffffff


def hierarchy(cache,springboard):
    low=cache.maps[0][0]
    def target(raw):
        return low+(raw&0x3ffffffff) if raw else 0
    def record(addr,meta):
        need(addr and not addr%8,'Class pointer')
        isa,parent,_,_,data=struct.unpack('<5Q',cache.read(addr,40))
        ro=target(data)&~7
        flags,start,size,_,_,name,methods=struct.unpack('<IIIIQQQ',cache.read(ro,40))
        need((flags&1)==meta and start<=size<=1048576,'Class layout')
        return target(isa),target(parent),target(name),size,target(methods)

    initial=[]
    scan(cache,springboard,catalog=initial)
    order=[r[2] for r in initial]
    known=set(order)
    need(len(known)==len(order)==2905,'Seed classes')
    classes={}
    seed=len(order)
    for pos,addr in enumerate(order):
        isa,parent,label,size,methods=record(addr,False)
        _,mp,ml,_,cm=record(isa,True)
        name,sep,_=cache.read(label,128).partition(b'\0')
        need(name and sep and ml==label,'Class name')
        classes[addr]=(name.decode(),isa,parent,size,mp,methods,cm)
        if parent and parent not in known:
            need(len(order)<3500,'Class limit')
            known.add(parent)
            order.append(parent)
        if pos+1==seed: boundary=len(order)
    need(len({v[0] for v in classes.values()})==len(order),'Duplicate class names')
    need(boundary-seed==118,'External parent count')
    depth=check_chains(classes)
    owners={}
    for path in cache.images:
        for encoded, in class_list(cache,path,optional=True):
            addr=target(encoded)
            if addr in known:
                need(addr not in owners,'Multiple defining images')
                owners[addr]=path
    need(owners.keys()==known,'Unresolved defining image')
    return classes,owners,boundary,depth


def check_chains(classes):
    deepest=0
    for addr,(_,_,parent,_,mp,_,_) in classes.items():
        if parent:
            need(parent in classes and classes[parent][1]==mp,'Superclass and metaclass disagree')
        seen=set()
        while addr:
            need(addr not in seen,'Superclass cycle')
            seen.add(addr)
            addr=classes[addr][2]
        deepest=max(deepest,len(seen)-1)
    return deepest


def method_lists(cache,address,images):
    if not address: return
    need(address&3 in (0,1),'Method list alignment')
    if not address&1:
        yield DIRECT,address
        return
    base=address-1
    width,count=struct.unpack('<II',cache.read(base,8))
    need(width==8 and 0<count<=4096,'Relative list header')
    for i,(value,) in enumerate(struct.iter_unpack('<q',cache.read(base+8,8*count))):
        image=value&65535
        offset=value>>16
        need(image<images and offset and not offset%4,'Relative list entry')
        yield image,base+8+8*i+offset


def method_entries(cache,address):
    flags,count=struct.unpack('<II',cache.read(address,8))
    if (flags,count)==(3,0): return b''
    need(flags==0xe000000f and 0<count<=8192,'Compact method list header')
    return cache.read(address+8,12*count)


def checked_string(buf,offset,start,end):
    need(start<=offset<end and (not offset or not buf[offset-1]),'String offset')
    stop=buf.find(b'\0',offset,min(end,offset+1024))
    need(stop>offset,'Unterminated or empty string')
    return buf[offset:stop+1]


def inspect_methods(cache,springboard,*,output=None):
    classes,owners,boundary,depth=hierarchy(cache,springboard)
    low=cache.maps[0][0]
    with cache.base.open('rb') as stream:
        stream.seek(464)
        offset,length=struct.unpack('<QQ',stream.read(16))
    need(length>=96,'Objective-C header size')
    opt=struct.unpack('<12Q',cache.read(low+offset,96))
    need(opt[0]&0xffffffff==4 and 0<opt[9]<opt[10]<opt[11]<=128*1024**2,'Objective-C buffer layout')
    buf=cache.read(low+opt[6],opt[11])
    info=low+opt[1]
    images,stride=struct.unpack('<II',cache.read(info,8))
    need(0<images<=len(cache.images) and stride==24,'Image references')
    headers=cache.read(info+8,images*stride)
    reverse={a:path for path,a in cache.images.items()}
    sources=[]
    for i in range(images):
        target=info+8+i*stride+struct.unpack_from('<q',headers,i*stride)[0]
        need(target in reverse,'Missing image header')
        sources.append(reverse[target])
    h=d=audit.SEED
    external=set()
    methods=[0,0]
    spring=groups=lists=empty=0
    for index,(addr,(name,meta,parent,size,_,instance,static)) in enumerate(classes.items()):
        owner=owners[addr]
        if index>=2905: external.add(owner)
        h=audit.mix(h,name.encode()+b'\0'+owner.encode()+b'\0'+struct.pack('<4Q',addr,meta,parent,size))
        if output:
            role='seed' if index<2905 else 'direct' if index<boundary else 'ancestor'
            output[0].writerow((owner,name,hex(addr),hex(meta),classes[parent][0] if parent else '<root>',
                                hex(parent),size,role))
        for side,base in enumerate((instance,static)):
            groups+=base&1
            for image,table in method_lists(cache,base,images):
                entries=method_entries(cache,table)
                count=len(entries)//12
                lists+=1
                empty+=not count
                methods[side]+=count
                if owner==springboard: spring+=count
                source=owner if image==DIRECT else sources[image]
                d=audit.mix(d,struct.pack('<5Q',addr,side,table,image,count)+source.encode()+b'\0')
                for j,(sel,types,imp) in enumerate(struct.iter_unpack('<IIi',entries)):
                    selector=checked_string(buf,sel,0,opt[9])
                    signature=checked_string(buf,types,opt[10],opt[11])
                    target=table+16+j*12+imp
                    need(imp and not target%4,'Method target alignment')
                    cache.location(target,4)
                    d=audit.mix(d,selector+signature+struct.pack('<Q',target))
                    if output:
                        output[1].writerow((name,'+' if side else '-',selector[:-1].decode(),
                                            signature[:-1].decode(),owner,source,hex(table),j))
    return dict(classes=len(classes),direct=boundary-2905,ancestors=len(classes)-boundary,
                images=len(external),depth=depth,hierarchy=h,groups=groups,lists=lists,empty=empty,
                instance=methods[0],static=methods[1],spring=spring,digest=d)


def method_lines(m):
    return [f"LIBKERNEL parents {m['direct']} direct {m['ancestors']} transitive {m['images']} images {m['classes']} classes depth {m['depth']} digest {m['hierarchy']}",
            f"LIBKERNEL methods {m['groups']} groups {m['lists']} lists {m['empty']} empty",
            f"LIBKERNEL methods {m['instance']} instance {m['static']} class {m['spring']} SpringBoard digest {m['digest']}"]



def negative_controls():
    # Exercise malformed metadata with small in-memory copies. Never write
    # to any cache mapping or alter the four seed images.
    class Memory:
        def __init__(self,data): self.data=data
        def read(self,addr,n): return audit.cut(self.data,addr,n)

    def lists(width,count,entry):
        data=struct.pack('<IIq',width,count,entry)
        return list(method_lists(Memory(data),1,4))

    def items(flags,count):
        return method_entries(Memory(struct.pack('<II',flags,count)),0)

    need(lists(8,1,(-4<<16)|2)==[(2,4)],'Signed relative list offset')
    need(items(3,0)==b'','Empty list')
    root=('Root',16,0,8,8,0,0)
    child=('Child',32,8,16,16,0,0)
    need(check_chains({8:root,24:child})==1,'Single parent')
    cases=[
        lambda: check_chains({24:child}),
        lambda: check_chains({8:root,24:('Child',32,8,16,32,0,0)}),
        lambda: check_chains({8:('Root',16,24,8,32,0,0),24:child}),
        lambda: lists(12,1,1<<16),
        lambda: lists(8,4097,4<<16),
        lambda: lists(8,1,0),
        lambda: lists(8,1,(4<<16)|4),
        lambda: lists(8,1,2<<16),
        lambda: items(3,1),
        lambda: items(0xe000000f,8193),
        lambda: items(0xe000000f,1),
        lambda: checked_string(b'abc',0,0,3),
        lambda: checked_string(b'abc\0',1,0,4),
        lambda: checked_string(b'\0',0,0,1),
        lambda: checked_string(b'abc\0',4,0,4),
    ]
    for i,attempt in enumerate(cases):
        try: attempt()
        except ValueError: continue
        raise AssertionError(('Invalid metadata accepted',i))
    print(f'PASS {len(cases)} malformed ancestry, group, method and string cases rejected')


def verify_methods(lab,work,report):
    negative_controls()
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    classes=work/'class-index.tsv'
    methods=work/'method-index.tsv'
    with classes.open('w',newline='') as c,methods.open('w',newline='') as m:
        writers=[csv.writer(f,delimiter='\t',lineterminator='\n') for f in (c,m)]
        writers[0].writerow(('Image','Class','Class VA','Metaclass VA','Superclass','Superclass VA',
                             'Instance bytes','Origin'))
        writers[1].writerow(('Class','Kind','Selector','Type encoding','Class image','List image',
                             'List VA','Entry'))
        actual=inspect_methods(cache,report['roots'][0],output=writers)
    need(actual==report['methods'],'Method catalog disagreement')
    with classes.open(newline='') as f:
        rows=list(csv.DictReader(f,delimiter='\t'))
    names={r['Class'] for r in rows}
    need(len(names)==actual['classes'] and all(r['Superclass'] in names|{'<root>'} for r in rows),
         'Unresolved class in catalog')
    with (work/'external-parents.tsv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]),delimiter='\t',lineterminator='\n')
        writer.writeheader()
        writer.writerows(r for r in rows if r['Origin']!='seed')
    write_browser(work)
    print(f"PASS {len(rows)} classes, {actual['instance']+actual['static']} method entries, all parents resolved")


def write_browser(work):
    from pathlib import Path
    classes=[]
    indices={}
    methods=[]
    with (work/'class-index.tsv').open(newline='') as f:
        for row in csv.DictReader(f,delimiter='\t'):
            name=row['Class']
            indices[name]=len(classes)
            classes.append([name,row['Superclass'],Path(row['Image']).name,
                            row['Origin'],int(row['Instance bytes'])])
    with (work/'method-index.tsv').open(newline='') as f:
        for row in csv.DictReader(f,delimiter='\t'):
            methods.append([indices[row['Class']],row['Kind'],row['Selector'],
                            row['Type encoding'],Path(row['List image']).name])
    template=Path(__file__).with_name('method_browser.html').read_text(encoding='utf-8')
    need(template.count('__CATALOG__')==1,'Catalog template')
    data=json.dumps([classes,methods],separators=(',',':')).replace('<',r'\u003c')
    (work/'method-browser.html').write_text(template.replace('__CATALOG__',data),encoding='utf-8')
