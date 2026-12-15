"""Read and validate pinned SpringBoard methods in a local shared cache."""
import hashlib, json, struct
from types import SimpleNamespace
from inventory import audit
from frameworks import need
from entry_model import branch, page
from method_index import method_lists, method_entries


def read_source(lab,pins,label):
    folder=lab/'storage-lab/userspace'
    c=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    low=c.maps[0][0]
    def u(a): return audit.u32(c.read(a,4),0)
    def q(a): return struct.unpack('<Q',c.read(a,8))[0]
    def ptr(a): return low+(q(a)&0x3ffffffff)
    def string(a): return audit.string(c.read(a,160),0)
    def pair(a,scale=1): return page(a,u(a))+(u(a+4)>>10&4095)*scale
    def target(a): return branch(a,u(a))
    def selector(pc,name):
        stub=target(pc)
        need(u(stub)&0x9f00001f==0x90000001 and u(stub+4)&0xffc003ff==0x91000021 and
             u(stub+8)>>26==5 and string(pair(stub))==name,label+' selector '+name)
    with c.base.open('rb') as f:
        f.seek(464)
        strings=low+q(low+struct.unpack('<Q',f.read(8))[0]+48)
    def ro(cls): return ptr(cls+32)&~7
    def method(cls,name):
        needle=name.encode()+b"\0"
        found=[t+16+i*12+delta for _,t in method_lists(c,ptr(ro(cls)+32),len(c.images))
               if u(t)==0xe000000f
               for i,(s,_,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(c,t)))
               if c.read(strings+s,len(needle))==needle]
        need(len(found)==1,'Method '+name)
        return found[0]
    def named(pc,name):
        cls=ptr(pair(pc,8))
        need(string(ptr(ro(cls)+24))==name,label+' class '+name)
        return cls
    ranges,b={},{}
    def code(key,addr):
        count,digest=pins[key]
        raw=c.read(addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,label+' source '+key)
        ranges[key]=[addr,len(raw),audit.mix(audit.SEED,raw)]
        b[key]=struct.unpack('<%dI'%count,raw)
        return addr
    return SimpleNamespace(cache=c,ranges=ranges,words=b,u=u,q=q,ptr=ptr,string=string,pair=pair,
                           target=target,selector=selector,ro=ro,method=method,named=named,code=code)
