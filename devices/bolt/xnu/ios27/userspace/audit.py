"""Static loader compatibility check for the pinned 24A446 restore image. No execution."""
from collections import Counter, deque
from pathlib import Path
from functools import lru_cache
import json, os, struct, subprocess, sys, uuid
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from stage import digest

CACHE='System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e'
LAUNCH='sbin/launchd'
DYLD='usr/lib/dyld'
KEY='d69e159366be36e7bbfde46431d3d45b'
DEPS={12:'load',0x80000018:'weak',0x8000001f:'reexport',0x80000023:'upward'}

def need(ok,msg):
    if not ok: raise ValueError(msg)

def cut(b,start,size):
    need(0<=start<=len(b) and 0<=size<=len(b)-start,'Truncated metadata')
    return b[start:start+size]

def u32(b,pos): return struct.unpack('<I',cut(b,pos,4))[0]
def string(b,pos):
    stop=b.find(b'\0',pos)
    need(0<=pos<=stop and stop-pos<4096,'Invalid string')
    return b[pos:stop].decode()

def macho(b):
    magic,cpu,subtype,kind,n,size=struct.unpack_from('<6I',b)
    need(magic==0xfeedfacf and cpu==0x100000c and subtype&0xffffff==2,'Expected ARM64e')
    need(n<=4096 and size<=2**20,'Load command limit')
    cmds=cut(b,32,size)
    meta=dict(kind=kind,dependencies=[],cpu_subtype=subtype)
    off=0
    for _ in range(n):
        cmd,length=struct.unpack('<II',cut(cmds,off,8))
        need(length>=8 and length%8==0,'Load command size')
        block=cut(cmds,off,length)
        if cmd in DEPS or cmd in (13,14,15):
            name=string(block,u32(block,8))
            if cmd in DEPS: meta['dependencies'].append((name,DEPS[cmd]))
            else: meta[{13:'id',14:'interpreter',15:'interpreter'}[cmd]]=name
        elif cmd in (0x80000033,0x80000034):
            meta['exports' if cmd==0x80000033 else 'fixups']=struct.unpack('<II',cut(block,8,8))
        elif cmd==0x80000022:
            meta['exports']=struct.unpack('<II',cut(block,40,8))
        elif cmd==25 and block[8:24].rstrip(b'\0')==b'__LINKEDIT':
            meta['linkedit']=struct.unpack('<QQQQ',cut(block,24,32))
        elif cmd==27: meta['uuid']=str(uuid.UUID(bytes=cut(block,8,16)))
        elif cmd==0x80000028: meta['entry']='LC_MAIN'
        elif cmd==5: meta['entry']='LC_UNIXTHREAD'
        off+=length
    need(off==size,'Load command length')
    return meta

def imports(data,meta):
    b=cut(data,*meta['fixups'])
    ver,starts,imp,sym,count,fmt,compression=struct.unpack_from('<7I',b)
    need((ver,fmt,compression)==(0,1,0) and imp+count*4<=sym<=len(b),'Unexpected import encoding')
    pages=[]
    num=u32(b,starts)
    need(num<=256 and starts+4+num*4<=imp,'Invalid segment starts')
    for i in range(num):
        rel=u32(b,starts+4+4*i)
        if not rel: continue
        off=starts+rel
        length,page,fmt,_,_,n=struct.unpack('<IHHQIH',cut(b,off,22))
        need(22+2*n<=length and off+length<=imp,'Invalid starts')
        pages.append(dict(segment=i,page_size=page,pointer_format=fmt,pages=n))
    meta['chains']=pages
    items=[]
    for i in range(count):
        value=u32(b,imp+4*i)
        ordinal=value&255
        need(1<=ordinal<=len(meta['dependencies']),'Unsupported library ordinal')
        name=string(b,sym+(value>>9))
        items.append((meta['dependencies'][ordinal-1][0],name,bool(value&256)))
    return items

def uleb(b,p):
    value=0
    for shift in range(0,64,7):
        byte=cut(b,p,1)[0]
        p+=1
        value|=(byte&127)<<shift
        if byte<128:
            need(value<1<<64,'ULEB overflow')
            return value,p
    raise ValueError('Unterminated ULEB')

def lookup(b,name):
    if not b: return None
    pos=0
    while True:
        term,p=uleb(b,pos)
        payload=cut(b,p,term)
        if not name:
            if not term: return None
            flags,q=uleb(payload,0)
            if flags&8:
                ordinal,q=uleb(payload,q)
                return ordinal,string(payload,q)
            return 0,''
        p+=term
        count=cut(b,p,1)[0]
        p+=1
        for _ in range(count):
            label=string(b,p)
            need(label,'Empty export edge')
            target,p=uleb(b,p+len(label.encode())+1)
            if name.startswith(label):
                pos=target
                name=name[len(label):]
                break
        else: return None

class Cache:
    def __init__(self,folder,reference):
        self.base=folder/CACHE
        b=self.base.read_bytes()
        self.maps=[]
        self.files=[]
        self.images={}
        need(b[88:104].hex()==KEY and uuid.UUID(reference['uuid']).hex==KEY,'Cache version')
        sub,count=struct.unpack_from('<II',b,392)
        need(count==77,'Expected 77 subcaches')
        for i in range(count+1):
            entry=cut(b,sub+56*(i-1),56) if i else None
            suffix=string(entry,24) if i else ''
            need('/' not in suffix and (not i or suffix.startswith(f'.{i:02d}')),'Subcache name')
            path=Path(str(self.base)+suffix)
            need(path.is_file() and not path.is_symlink(),'Missing cache '+suffix)
            with path.open('rb') as f: head=f.read(16384)
            need(head[:16]==b'dyld_v1  arm64e\0' and (not i or head[88:104]==entry[:16]),'Subcache identity '+suffix)
            off,n=struct.unpack_from('<II',head,312)
            need(0<n<=128,'Mapping count')
            self.files.append(path)
            for k in range(n):
                addr,size,offset=struct.unpack('<QQQ',cut(head,off+56*k,24))
                need(size and offset+size<=path.stat().st_size,'Truncated mapping '+suffix)
                self.maps.append((addr,addr+size,i,offset))
        self.maps.sort()
        need(all(a[1]<=b[0] for a,b in zip(self.maps,self.maps[1:])),'Mapping overlap')
        io,ic=struct.unpack_from('<II',b,448)
        need(ic==len(reference['dylibs'])==4684,'Image count')
        other={r['name']:r['load_address'] for r in reference['dylibs']}
        for i in range(ic):
            addr,_,_,path=struct.unpack('<QQQI',cut(b,io+i*32,28))
            name=string(b,path)
            need(other.get(name)==addr and name not in self.images,'Index disagreement '+name)
            self.images[name]=addr

    def location(self,addr,size):
        for start,end,i,base in self.maps:
            if start<=addr and addr+size<=end:
                return i,base+addr-start
        raise ValueError('No mapping for image metadata')

    def read(self,addr,n):
        i,off=self.location(addr,n)
        with self.files[i].open('rb') as f:
            f.seek(off)
            data=f.read(n)
        need(len(data)==n,'Truncated cache data')
        return data

    @lru_cache(None)
    def image(self,name):
        addr=self.images[name]
        n=u32(self.read(addr,32),20)
        need(n<=2**20,'Load command limit')
        meta=macho(self.read(addr,32+n))
        need(meta['kind']==6,'Expected MH_DYLIB')
        return meta

    @lru_cache(None)
    def trie(self,library):
        meta=self.image(library)
        off,n=meta.get('exports',(0,0))
        if not n: return b''
        va,_,fo,length=meta['linkedit']
        need(fo<=off and off+n<=fo+length,'Export bounds '+library)
        return self.read(va+off-fo,n)

    def route(self,library,name,seen):
        if (library,name) in seen or library not in self.images: return None
        seen.add((library,name))
        deps=self.image(library)['dependencies']
        result=lookup(self.trie(library),name)
        if result:
            ordinal,alias=result
            if not ordinal: return []
            need(1<=ordinal<=len(deps),'Reexport ordinal')
            child=deps[ordinal-1][0]
            tail=self.route(child,alias or name,seen)
            return None if tail is None else [('S',child)]+tail
        for lib,kind in deps:
            if kind=='reexport':
                tail=self.route(lib,name,seen)
                if tail is not None: return [('L',lib)]+tail
        return None


def bind_sites(data,meta):
    """Read the ordered import indices and authentication flags for this launchd."""
    chain=cut(data,*meta['fixups'])
    start=u32(chain,4)
    result=[]
    for desc in meta['chains']:
        ptr=start+u32(chain,start+4+4*desc['segment'])
        _,page,fmt,offset,_,pages=struct.unpack('<IHHQIH',cut(chain,ptr,22))
        need(page==16384 and fmt==12,'Expected ARM64e format 12')
        for j in range(pages):
            pos=struct.unpack('<H',cut(chain,ptr+22+2*j,2))[0]
            if pos==65535: continue
            while True:
                need(pos%8==0 and pos<=page-8,'Invalid site location')
                entry=struct.unpack('<Q',cut(data,offset+j*page+pos,8))[0]
                if (entry>>62)&1:
                    index=entry&0xffffff
                    need(index<meta['import_count'],'Invalid import index')
                    result.append((index,entry>>63))
                delta=(entry>>51)&2047
                if not delta: break
                pos+=delta*8
    need(Counter(a for _,a in result)==Counter({0:meta['sites']['bind'],1:meta['sites']['auth-bind']}),
         'Unexpected bind site counts')
    return result


def site_counts(path,reference=None):
    text=subprocess.check_output(['/usr/bin/dyld_info','-fixups',path],text=True)
    counts=Counter()
    for line in text.splitlines():
        row=line.split()
        if len(row)>=5 and row[2].startswith('0x'):
            need(row[3] in ('bind','auth-bind','rebase','auth-rebase'),'Unknown fixup')
            counts[row[3]]+=1
            if reference is not None and row[3] in ('bind','auth-bind'):
                reference.append((row[3]=='auth-bind',row[4],'[weak-import]' in row))
    need(counts,'No fixup sites')
    return dict(counts)

def verify_bindings(bindings,rows,reference):
    # dyld_info abbreviates these 24A446 install names at the first period.
    labels={row['library']:Path(row['library']).name.split('.')[0] for row in rows}
    need(len(set(labels.values()))==len(labels),'Ambiguous short library name')
    need({index for index,_ in bindings}==set(range(len(rows))),'Unused or unknown import')
    actual=[]
    for index,auth in bindings:
        row=rows[index]
        actual.append((bool(auth),labels[row['library']]+'/'+row['symbol'],row['weak']))
    need(actual==reference,'Binding sequence disagrees with dyld_info')


PAGE=16384
SEED=14695981039346656037

def mix(value,data):
    for byte in data:
        value=((value^byte)*1099511628211)&0xffffffffffffffff
    return value

def sample_pages(start,length,offset):
    need(start>=0 and length>0 and offset>=0 and start+length<2**64
         and offset+length<=2**32 and (start|length|offset)%PAGE==0,'Cache range')
    count=length//PAGE
    return sorted({0,count//2,count-1})

def mapping_probe(cache):
    value=SEED
    total=samples=0
    for start,end,_,offset in cache.maps:
        size=end-start
        pages=sample_pages(start,size,offset)
        total+=size
        value=mix(value,struct.pack('<QQQ',start,size,offset))
        for page in pages:
            value=mix(value,cache.read(start+page*PAGE,PAGE))
            samples+=1
    return dict(size=total,pages=samples,digest=value)

def startup_target(base,offset,text):
    target=base+offset
    need(text and text[0]<=target<=text[1]-4 and target%4==0 and target<2**64,
         'Initializer outside aligned __text')
    return target

def startup_probe(cache,order):
    value=SEED
    images={}
    for name in order:
        base=cache.images[name]
        value=mix(value,struct.pack('<Q',base))
        size=u32(cache.read(base,32),20)
        cmds=cache.read(base+32,size)
        cursor=0
        text=None
        offsets=[]
        classes=categories=0
        while cursor<size:
            kind,length=struct.unpack('<II',cut(cmds,cursor,8))
            need(length>=8 and kind not in (0x11,0x1a),'Unsupported startup command')
            cmd=cut(cmds,cursor,length)
            cursor+=length
            if kind!=25: continue
            count=u32(cmd,64)
            need(length==72+80*count,'Section count')
            start,span=struct.unpack('<QQ',cut(cmd,24,16))
            for i in range(count):
                s=cut(cmd,72+i*80,80)
                label=s[:16].rstrip(b'\0')
                section=u32(s,64)&255
                need(section not in (9,10,21),'Unexpected function pointer list')
                if section!=22 and label not in (b'__text',b'__objc_nlclslist',b'__objc_nlcatlist'):
                    continue
                addr,n=struct.unpack_from('<QQ',s,32)
                need(start<=addr<=addr+n<=start+span<2**64,'Section outside segment')
                if label==b'__text':
                    need(text is None and section==0 and u32(cmd,60)&4,'Code section')
                    text=(addr,addr+n)
                    continue
                need(n<=65536 and (addr|n)%4==0,'Startup table alignment')
                raw=cache.read(addr,n)
                value=mix(mix(value,s[:48]),raw)
                if section==22:
                    need(n and not offsets and label==b'__init_offsets','Initializer section')
                    need(u32(cmd,60)&3==1,'Writable or unreadable initializer table')
                    offsets=[x for x, in struct.iter_unpack('<I',raw)]
                else:
                    need((addr|n)%8==0,'Objective-C list alignment')
                    if label==b'__objc_nlclslist': classes+=n//8
                    else: categories+=n//8
        for off in offsets:
            value=mix(value,cache.read(startup_target(base,off,text),4))
        if offsets or classes or categories:
            images[name]=dict(offsets=len(offsets),classes=classes,categories=categories)
    totals={k:sum(row[k] for row in images.values()) for k in ('offsets','classes','categories')}
    return dict(images=images,with_offsets=sum(bool(row['offsets']) for row in images.values()),
                digest=value,**totals)


def dependency_plan(direct,graph):
    """Model a dependency walk, without inferring dyld's runtime callback order."""
    active=set()
    done=set()
    order=[]
    back_edges=[]
    deferred=0
    for root in direct:
        if root in done: continue
        stack=[(root,iter(graph[root]))]
        active.add(root)
        while stack:
            name,edges=stack[-1]
            edge=next(edges,None)
            if edge is None:
                stack.pop()
                active.remove(name)
                done.add(name)
                order.append(name)
                continue
            child,mode=edge
            if mode=='upward':
                deferred+=1
            elif child not in graph:
                need(mode=='weak','Missing startup dependency')
            elif child in active:
                back_edges.append((name,child))
            elif child not in done:
                active.add(child)
                stack.append((child,iter(graph[child])))
    need(done==set(graph) and len(order)==len(graph),'Incomplete startup traversal')
    return dict(order=order,back_edges=back_edges,deferred=deferred)


def audit(lab):
    out=lab/'storage-lab/userspace'
    folder=out/'inspect'
    reference=json.loads((out/'ipsw.json').read_text())
    cache=Cache(folder,reference)
    inventory=json.loads((lab/'ios-inputs/24A446/inspection/inventory.json').read_text())
    report={'cache_images':len(cache.images),'cache_files':len(cache.files),'mappings':len(cache.maps)}
    reference_sites=[]
    for name,kind in [(DYLD,7),(LAUNCH,2)]:
        file=folder/name
        need(digest(file)==inventory['system']['programs'][name]['sha256'],'Unexpected program '+name)
        content=file.read_bytes()
        meta=macho(content)
        need(meta['kind']==kind and meta['interpreter']=='/'+DYLD,'Unexpected interpreter')
        table=imports(content,meta)
        meta['import_count']=len(table)
        meta["sites"]=site_counts(file,reference_sites if name==LAUNCH else None)
        print(name,meta["sites"])
        report[name]=meta
    direct=[lib for lib,_ in meta['dependencies']]
    need(len(direct)==10 and len(table)==705,'Profile mismatch')
    queue=deque(direct)
    visited=set()
    discovery=[]
    outside={}
    while queue:
        lib=queue.popleft()
        if lib in visited: continue
        visited.add(lib)
        discovery.append(lib)
        for dep,mode in cache.image(lib)['dependencies']:
            if dep in cache.images: queue.append(dep)
            else: outside.setdefault(dep,set()).add(mode)
    need(all(v=={'weak'} for v in outside.values()),'Required dependency missing')
    report['closure']=sorted(visited)
    report['mapping_probe']=mapping_probe(cache)
    report['startup']=startup_probe(cache,discovery)
    report['plan']=dependency_plan(direct,{lib:cache.image(lib)['dependencies'] for lib in discovery})
    report['outside_cache']={k:sorted(v) for k,v in outside.items()}
    report['direct']={name:dict(subcache=cache.location(cache.images[name],32)[0],
                                uuid=cache.image(name)['uuid']) for name in direct}
    rows=[]
    summary=Counter()
    for library,symbol,weak in table:
        route=cache.route(library,symbol,set())
        provider=None if route is None else (route[-1][1] if route else library)
        result=('weak_absent' if weak else 'unresolved') if not provider else (
            'direct' if provider==library else 'reexport')
        summary[result]+=1
        rows.append(dict(library=library,symbol=symbol,weak=weak,provider=provider,result=result,route=route))
    report['imports']=rows
    report['bindings']=bind_sites(content,meta)
    verify_bindings(report['bindings'],rows,reference_sites)
    need(all(row['route'] is not None for row in rows),'Incomplete provider routes')
    patterns=[''.join(step for step,_ in row['route']) or 'D' for row in rows]
    report['routes']=dict(Counter(patterns))
    report['bind_routes']=dict(Counter(patterns[i] for i,_ in report['bindings']))
    print('Import routes',report['routes'],'binding routes',report['bind_routes'])
    report['counts']=dict(summary)
    (out/'audit.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Matched',len(cache.images),'images in',len(cache.files),'files with',len(cache.maps),'mappings')
    print('Launchd static dependencies',len(visited),'in cache and',len(outside),'outside')
    print('Import lookup',dict(summary))
    need(not summary['unresolved'],'Required symbols unavailable')

if __name__=='__main__':
    os.umask(0o077)
    audit(Path(sys.argv[1]).resolve())
