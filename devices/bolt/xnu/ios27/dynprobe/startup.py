"""Generate two project libraries with actual Mach-O initializer offsets."""
import re, struct, subprocess, zlib
from profiles import imports, macho, need
from audit import cut, u32, startup_target, dependency_plan

ALPHA='/usr/lib/libAlpha.dylib'
BETA='/usr/lib/libBeta.dylib'
ROOTS=[ALPHA,BETA]


def inspect(path,identity,dep,system):
    data=path.read_bytes()
    info=macho(data)
    need(info['kind']==6 and info['id']==identity and 49152<len(data)<65536,'Constructor library')
    need(info['dependencies']==[system]+([(dep,'load')] if dep else []),'Initializer edges')
    need(not imports(data,info) and not info['chains'],'Unexpected initializer imports')
    sections={}
    pos=32
    for _ in range(u32(data,16)):
        cmd,size=struct.unpack_from('<II',data,pos)
        block=cut(data,pos,size)
        pos+=size
        if cmd!=25: continue
        vm,span,fileoff,length=struct.unpack_from('<QQQQ',block,24)
        count=u32(block,64)
        need(vm==fileoff and length<=span and vm+length<=len(data) and size==72+80*count,'Segment')
        for j in range(count):
            row=cut(block,72+80*j,80)
            key=row[:16].rstrip(b'\0')
            addr,n=struct.unpack_from('<QQ',row,32)
            need(vm<=addr<=addr+n<=vm+length and u32(row,48)==addr,'Section')
            need(key not in sections and (u32(row,64)&255) not in (9,10,21),'Unexpected section')
            sections[key]=(addr,n,u32(block,60),u32(row,64)&255)
    start,n,prot,kind=sections[b'__text']
    need(start==16384 and n<=16384 and prot==5 and kind==0,'Constructor text')
    table,size,prot,kind=sections[b'__init_offsets']
    need(size==8 and table%4==0 and start+n<=table<=32768-8 and prot==5 and kind==22,'Offsets')
    need(sections[b'__state']==(32768,4,3,0) and u32(data,32768)==0,'Initial state')
    targets=struct.unpack_from('<II',data,table)
    for off in targets: startup_target(0,off,(start,start+n))
    listing=subprocess.check_output(['/usr/bin/dyld_info','-inits',path],text=True)
    names=[(int(addr,16),symbol) for addr,symbol in re.findall(r'^\s*0x([0-9a-fA-F]+)\s+(_\w+)$',listing,re.M)]
    need(names==list(zip(targets,['_first','_second'])) and targets[0]!=targets[1],'Initializer order')
    return (len(data),zlib.crc32(data),table,*targets)


def link(lab,out,here,cc,ld,call,system):
    # Build the two independent libraries first so both sides of the cycle
    # can link against real install names. The disk selects the final pair.
    rows=[]
    for name,identity,dep in [
        ('Alpha',ALPHA,None),('Beta',BETA,None),('AlphaEdge',ALPHA,BETA),
        ('BetaEdge',BETA,ALPHA),('BadBeta',BETA,None)]:
        obj=name+'.o'
        cc(here/'constructors.c',obj,'-I',lab/'hakios/tools/qemu-init',
           f'-DFIRST_LIBRARY={int(identity==ALPHA)}',f'-DWRONG_STATE={int(name=="BadBeta")}')
        flags=['-needed_library',dep.split('/')[-1]] if dep else []
        file='lib'+name+'.dylib'
        call(*ld,'-L.','-lSystem','-dylib','-no_warn_inits','-install_name',identity,obj,*flags,'-o',file)
        size,crc,table,first,second=inspect(out/file,identity,dep,system)
        rows.append(f'    {{{ROOTS.index(identity)}, {size}, {crc}u, {table}, {{{first}, {second}}}}},')
    (out/'constructors.inc').write_text('\n'.join(rows)+'\n')
    return [item for lib in ROOTS for item in ('-needed_library',lib.split('/')[-1])]


def scenarios():
    def case(alpha,beta,code):
        files={'libProbe.dylib':'libProbe2.dylib','libAlpha.dylib':'lib'+alpha+'.dylib'}
        if beta: files['libBeta.dylib']='lib'+beta+'.dylib'
        steps=['DYN resolved original']
        if code in (124,125): return files,code,steps
        graph={ALPHA:[(BETA,'load')] if alpha=='AlphaEdge' else [],
               BETA:[(ALPHA,'load')] if beta=='BetaEdge' else []}
        walk=dependency_plan(ROOTS,graph)
        if walk['back_edges']: steps.append('DYN cycle deferred')
        for name in walk['order']:
            lib='Alpha' if name==ALPHA else 'Beta'
            steps.extend(['DYN '+lib+' first','DYN '+lib+' second'])
            if beta=='BadBeta' and lib=='Beta': break
        if code<100:
            steps+=['DYN initialized once','DYN 10 binds 202 rebases read-only']
        return files,code,steps
    return {'base':case('AlphaEdge','Beta',57),
            'cycle':case('AlphaEdge','BetaEdge',57),
            'reverse':case('Alpha','BetaEdge',58),
            'missing':case('AlphaEdge',None,124),
            'wrong':case('AlphaEdge','Alpha',125),
            'badstate':case('AlphaEdge','BadBeta',128)}
