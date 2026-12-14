"""Independent, read-only class inventory for the pinned 24A446 dyld cache."""
import struct
from inventory import audit
from frameworks import OBJC,XPC,CF,need


def class_list(cache,path,*,optional=False):
    base=cache.images[path]
    header=cache.read(base,32)
    count,length=struct.unpack_from('<II',header,16)
    need(length<=1024*1024,'Image header limit')
    commands=cache.read(base+32,length)
    found=[]
    at=0
    for _ in range(count):
        cmd,size=struct.unpack_from('<II',commands,at)
        need(8<=size<=len(commands)-at and not size%8,'Command size')
        if cmd==25:
            start,span=struct.unpack_from('<QQ',commands,at+24)
            need(size==72+80*audit.u32(commands,at+64),'Segment size')
            for i in range(at+72,at+size,80):
                if commands[i:i+16].rstrip(b'\0')!=b'__objc_classlist': continue
                addr,n=struct.unpack_from('<QQ',commands,i+32)
                need(start<=addr and addr+n<=start+span and 0<n<=(32768 if optional else 4096)*8 and not n%8,'Class list bounds')
                found.append(cache.read(addr,n))
        at+=size
    if optional and at==length and not found: return ()
    need(at==length and len(found)==1,'Expected one class list')
    return struct.iter_unpack('<Q',found[0])


def scan(cache,springboard,*,catalog=None):
    low=cache.maps[0][0]
    def target(encoded):
        # Shared-cache slide format 5 stores a 34-bit relative address.
        return low+(encoded&0x3ffffffff) if encoded else 0
    def record(address,meta):
        need(address and not address%8,'Unaligned class')
        isa,parent,_,_,data=struct.unpack('<5Q',cache.read(address,40))
        ro=target(data)&~7
        flags,start,size,_,_,name=struct.unpack('<IIIIQQ',cache.read(ro,32))
        need(bool(flags&1)==meta and start<=size<=1048576,'Invalid class layout')
        return target(isa),target(parent),target(name),size

    names={}
    digest=audit.SEED
    counts=[]
    for path in (OBJC,XPC,CF,springboard):
        before=len(names)
        for encoded, in class_list(cache,path):
            addr=target(encoded)
            meta,parent,label,size=record(addr,False)
            _,_,meta_label,_=record(meta,True)
            need(label and meta_label==label,'Metaclass name mismatch')
            name,separator,_=cache.read(label,128).partition(b'\0')
            need(name and separator and name not in names,'Invalid or repeated class name')
            names[name]=(addr,parent)
            if catalog is not None:
                catalog.append((path,name.decode('utf-8'),addr,meta,parent,size))
            digest=audit.mix(digest,name+b'\0'+struct.pack('<4Q',addr,meta,parent,size))
        counts.append(len(names)-before)
    need(counts==[5,36,141,2723],'Unexpected class distribution')
    need(names[b'SBIconController'][1]==names[b'NSObject'][0],'Expected NSObject parent')
    return dict(count=len(names),springboard=counts[-1],digest=digest)



def write_catalog(lab,work,report):
    """Keep the private names next to the raw boot logs, outside the fork."""
    import csv,json
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    rows=[]
    need(scan(cache,report['roots'][0],catalog=rows)==report['tagged'],'Class index changed')
    by_address={addr:name for _,name,addr,_,_,_ in rows}
    need(len(by_address)==len(rows),'Duplicate class address')
    parents={addr:parent for _,_,addr,_,parent,_ in rows}
    external=set()
    with (work/'class-index.tsv').open('w',newline='') as f:
        writer=csv.writer(f,delimiter='\t',lineterminator='\n')
        writer.writerow(('Image','Class','Class VA','Metaclass VA','Superclass','Superclass VA','Instance bytes'))
        for path,name,addr,meta,parent,size in rows:
            visited=set()
            current=addr
            while current in parents:
                need(current not in visited,'Superclass cycle')
                visited.add(current)
                current=parents[current]
            if parent and parent not in by_address: external.add(parent)
            label=by_address.get(parent,'<outside index>') if parent else '<root>'
            writer.writerow((path,name,hex(addr),hex(meta),label,hex(parent),size))
    print(f'PASS {len(rows)} class records, {len(external)} distinct external parents')
