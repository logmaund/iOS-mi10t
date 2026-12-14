"""Select complete two-instruction scalar accessors in private 24A446 inputs."""
import csv, json, re, struct
from collections import Counter
from inventory import audit
from frameworks import need
from instance_model import model
from ivar_index import index

RET=0xd65f03c0
OPS={'B':(0x39400000,0x39000002),'q':(0xf9400000,0xf9000002),
     'Q':(0xf9400000,0xf9000002),'d':(0xfd400000,0xfd000000)}
IDENT=r'[a-zA-Z_][a-zA-Z_0-9]*'
ATTR=re.compile(r'T([BqQd]),(R,)?N,(?:G('+IDENT+r'),)?(?:S('+IDENT+r':),)?V('+IDENT+r')')


def selectors(name,attrs):
    match=ATTR.fullmatch(attrs)
    if not match or not re.fullmatch(IDENT,name): return
    typ,ro,get,setter,field=match.groups()
    if ro and setter: return
    return typ,field,get or name,'' if ro else setter or 'set'+name[:1].upper()+name[1:]+':'


def accepts(typ,offset,store,words):
    scale=1 if typ=='B' else 8
    if offset<8 or offset%scale or offset//scale>=4096: return False
    return words==(OPS[typ][store] | ((offset//scale)<<10),RET)


def scan(cache,classes,entries,report,writer=None):
    from cache_lookup import Rows
    ivars,instances=Rows(),Rows()
    index(cache,classes,ivars)
    model(classes,entries,report['dependencies'],instances)
    available={r[0] for r in instances[1:] if r[4]=='proxy'}
    fields={(r[0],r[1]):r for r in ivars[1:]}
    methods={}
    for row in entries:
        if row[1]=='-' and row[5] in report['dependencies']:
            methods.setdefault((row[0],row[2]),[]).append(row)
    def read(a,fmt):
        return struct.unpack(fmt,cache.read(a,struct.calcsize(fmt)))
    def ptr(a):
        return cache.maps[0][0]+(a&0x3ffffffff) if a else 0
    def text(a):
        need(a,'Null property string')
        raw,sep,_=cache.read(ptr(a),2048).partition(b'\0')
        need(raw and sep,'Property string bounds')
        return raw.decode()
    def leaf(cls,sel,typ,offset,store):
        matches=methods.get((cls,sel),[])
        if len(matches)!=1: return
        _,_,_,abi,image,src,table,entry=matches[0]
        expected=('v20@0:8B16' if typ=='B' else 'v24@0:8'+typ+'16') if store else typ+'16@0:8'
        if image!=src or abi!=expected: return
        at=int(table,16)+16+12*int(entry)
        va=at+read(at,'<i')[0]
        words=read(va,'<II')
        if not va%4 and accepts(typ,offset,store,words): return va,words[0]
    counts=Counter(groups=0)
    digest=audit.SEED
    pool=[]
    if writer:
        writer.writerow(('Class','Property','Attributes','Field','Getter','Setter','Getter VA','Setter VA','Status'))
    for key,(im,cls,addr,*_) in enumerate(classes,1):
        if im!=report['roots'][0]: continue
        ro=ptr(read(int(addr,16)+32,'<Q')[0])&~7
        address=ptr(read(ro+64,'<Q')[0])
        if not address: continue
        if address&1:
            counts['groups']+=1
            continue
        stride,n=read(address,'<II')
        need(stride==16 and 0<n<=4096,'Direct property list')
        data=cache.read(address+8,n*stride)
        names=Counter(text(a) for a,b in struct.iter_unpack('<QQ',data))
        for j,(a,b) in enumerate(struct.iter_unpack('<QQ',data)):
            name,attrs=text(a),text(b)
            counts['rows']+=1
            spec=selectors(name,attrs) if names[name]==1 else None
            getter=setter=field=gva=sva=''
            status='metadata only'
            if spec:
                t,field,getter,setter=spec
                iv=fields.get((cls,field))
                status='unsupported receiver'
                if cls in available:
                    status='field mismatch'
                    if iv and iv[2]==t and iv[6]=='scalar':
                        g=leaf(cls,getter,t,iv[3],False)
                        s=leaf(cls,setter,t,iv[3],True) if setter else None
                        status='requires other implementation'
                        if g and (s or not setter):
                            status='read/write' if s else 'read only'
                            gva,sva=hex(g[0]),hex(s[0]) if s else ''
                            counts['getters']+=1
                            counts['setters']+=bool(s)
                            counts['custom']+=getter!=name or ',S' in attrs
                            counts['double']+=t=='d'
                            for va,op in ([g,s] if s else [g]):
                                pool.append(op)
                                digest=audit.mix(digest,struct.pack('<4Q',2*key,j,va,op))
            if writer: writer.writerow((cls,name,attrs,field,getter,setter,gva,sva,status))
    return dict(counts,digest=digest,pool=pool)


def assembly(info):
    # Only the validated instruction pairs are copied into private build output.
    return ('.text\n.p2align 3\n.globl _property_bodies\n_property_bodies:\n'+
            ''.join(f'.long {op:#x}, {RET:#x}\n' for op in info['pool'])+
            '.globl _property_end\n_property_end:\n.space 8\n')


def lines(info):
    return [s.format(**info) for s in (
        'LIBKERNEL properties {rows} direct declarations, {groups} grouped lists skipped',
        'LIBKERNEL properties {getters} getters {setters} setters digest {digest}',
        'LIBKERNEL properties {custom} custom selectors {double} doubles, compiled dot syntax and inheritance',
        'LIBKERNEL properties every body matched, neighboring bytes intact, unsupported sends rejected')]


def verify_text(lab,binary,info):
    import subprocess
    symbols=subprocess.check_output([lab/'bin/llvm-nm',binary],text=True)
    def address(name):
        match=re.findall(r'^([0-9a-f]+) T '+name+r'$',symbols,re.M)
        need(len(match)==1,'Missing or ambiguous accessor symbol')
        return int(match[0],16)
    start,end=address('_property_bodies'),address('_property_end')
    data=binary.read_bytes()
    # Both standalone interpreters are thin MH_DYLINKER images. Translate
    # through the actual section offset instead of assuming a zero slide.
    at=32
    spans=[]
    for i in range(struct.unpack_from('<I',data,16)[0]):
        cmd,size=struct.unpack_from('<II',data,at)
        need(size>=8 and at+size<=len(data),'Load command extent')
        if cmd==0x19:
            n=struct.unpack_from('<I',data,at+64)[0]
            need(72+80*n==size,'Mach-O section table extent')
            for section in range(at+72,at+size,80):
                name,seg,va,span,off=struct.unpack_from('<16s16sQQI',data,section)
                if name.rstrip(b'\0')==b'__text' and seg.rstrip(b'\0')==b'__TEXT':
                    need(va<=start<end<=va+span and off+span<=len(data),'Accessor text range')
                    spans.append(data[off+start-va:off+end-va])
        at+=size
    expected=b''.join(struct.pack('<II',op,RET) for op in info['pool'])
    need(spans==[expected],'Accessor bytes in linked text disagree with cache')

def verify_properties(lab,work,report):
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    def rows(name):
        with (work/(name+'-index.tsv')).open(newline='') as f:
            return list(csv.reader(f,delimiter='\t'))[1:]
    with (work/'property-index.tsv').open('w',newline='') as f:
        info=scan(cache,rows('class'),rows('method'),report,csv.writer(f,delimiter='\t',lineterminator='\n'))
    need(info==report['properties'],'Property catalog mismatch')
    for name in ('baseline','experimental'):
        verify_text(lab,work/name/'build/dyld',info)
        need((work/name/'build/property_bodies.s').read_text()==assembly(info),'Accessor source mismatch')
    for attr in ('TQ,D,N,V_x','TQ,R,N,SsetX:,V_x','T@,N,V_x','TQ,V_x','TQ,N,G,V_x',
                 'TQ,N,V_x,','TQ,N,Swrong,V_x','TQ,N,V','TQ,N,Gx:,V_x'):
        need(not selectors('x',attr),'Malformed or unsupported property')
    need(selectors('ready','TB,N,GisReady,SmarkReady:,V_flag')==('B','_flag','isReady','markReady:'),'Custom selectors')
    for typ,(get,put) in OPS.items():
        for store,op in enumerate((get,put)):
            offset=8
            op|=(8 if typ=='B' else 1)<<10
            for pair in ((op,0),(op^1,RET),(op^1024,RET),(op^0x400000,RET),(0x14000000,RET)):
                need(not accepts(typ,offset,store,pair),'Unexpected body accepted')
    write_browser(work)
    print('PASS property catalog, 9 rejected attributes and 40 altered accessor bodies')


def write_browser(work):
    from pathlib import Path
    with (work/'property-index.tsv').open(newline='') as f:
        rows=list(csv.reader(f,delimiter='\t'))[1:]
    template=Path(__file__).with_name('property_browser.html').read_text()
    data=json.dumps(rows,separators=(',',':')).replace('<',r'\u003c')
    need(template.count('__PROPERTIES__')==1,'Property browser template')
    (work/'property-browser.html').write_text(template.replace('__PROPERTIES__',data),encoding='utf-8')
