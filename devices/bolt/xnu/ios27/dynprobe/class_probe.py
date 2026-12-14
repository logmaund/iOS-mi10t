"""Check and package the fixed two-class ARM64e fixture."""
import json, re, struct, subprocess, zlib
from profiles import compare, decode, imports, macho, need
from audit import cut, string, u32

LIB='/usr/lib/libObjProbe.dylib'
BUILDS=[('Base',2,0),('Changed',4,0),('BadLoad',2,1)]


def check_inventory(lab):
    # Only use the prior data-only report. No Apple code or addresses enter the guest.
    report=json.loads((lab/'storage-lab/userspace/audit.json').read_text())
    providers={'/usr/lib/libobjc.A.dylib','/usr/lib/objc/libobjcMsgSend.dylib'}
    symbols={i:row['symbol'] for i,row in enumerate(report['imports']) if row['provider'] in providers}
    sites=[auth for i,auth in report['bindings'] if i in symbols]
    need(len(symbols)==23 and len(sites)==134 and sum(sites)==86,'Objective-C inventory changed')
    for name in ('_objc_msgSendSuper2','_class_createInstance','_objc_retain','_objc_release'):
        need(name in symbols.values(),'Missing Objective-C dependency '+name)
    need(report['startup']['classes']==70,'Unexpected non-lazy class inventory')
    print('PASS read-only inventory of 23 Objective-C imports, 134 binding sites and 70 non-lazy entries')


def inspect(path,tools,system):
    data=path.read_bytes()
    meta=macho(data)
    need(meta['kind']==6 and meta['id']==LIB and meta['dependencies']==[system] and
         not imports(data,meta) and 98304<len(data)<114688,'Objective-C image')
    sections={}
    pos=32
    for _ in range(u32(data,16)):
        cmd,size=struct.unpack_from('<II',data,pos)
        block=cut(data,pos,size)
        pos+=size
        if cmd!=25: continue
        vm,span,fileoff,length=struct.unpack_from('<QQQQ',block,24)
        count=u32(block,64)
        need(vm==fileoff and length<=span and vm+length<=len(data) and size==72+80*count,'Segment layout')
        for j in range(count):
            row=cut(block,72+80*j,80)
            name=row[:16].rstrip(b'\0')
            start,n=struct.unpack_from('<QQ',row,32)
            need(name not in sections and vm<=start<=start+n<=vm+span,'Section layout')
            sections[name]=(start,n)
    need(sections[b'__objc_classlist']==(32768,16) and sections[b'__objc_nlclslist']==(32784,16)
         and sections[b'__objc_classrefs']==(81920,16) and sections[b'__objc_superrefs']==(81936,8)
         and sections[b'__objc_data']==(65536,160),'Class section layout')
    text,size=sections[b'__text']
    need(text==16384 and size<=16384,'Code extent')
    need(len(compare(path))==13,'Authenticated metadata')
    auth=decode(data)
    symbols=subprocess.check_output([tools/'llvm-nm','-n',path],text=True)
    entry=int(re.search(r'^([0-9a-f]+) t _run_probe$',symbols,re.M)[1],16)
    need(text<=entry<=text+size-4 and entry%4==0,'Class test entry')
    listing=subprocess.check_output(['/usr/bin/dyld_info','-fixups','-objc',path],text=True)
    records={}
    for site,kind,target in re.findall(r'\s(0x\w+)\s+(auth-rebase|rebase)\s+(0x\w+)',listing):
        site,target=int(site,16),int(target,16)
        need(32768<=site<81944 and site%8==0 and site not in records,'Class fixup')
        raw=struct.unpack_from('<Q',data,site)[0]
        tag=0
        if kind=='auth-rebase':
            (_,key,ad,tag),expected,weak=auth.pop(site)
            need(key=='DA' and ad==1 and not weak and target==expected and
                 tag in (0xc310,0x6ae1,0xb5ab,0x61f8),'Metadata policy')
        else:
            need(raw>>62==0 and raw&((1<<51)-1)==target,'Plain rebase')
        need(16384<=target<82000,'Fixture target')
        records[site]=(target,tag,raw)
    need(len(records)==31 and not auth,'Fixup count')

    def ref(site): return records[site][0]
    def relative(site): return site+struct.unpack_from('<i',data,site)[0]
    root,child=ref(32768),ref(32776)
    need((root,child)==(ref(32784),ref(32792))==(ref(81920),ref(81928)) and
         ref(child+8)==root and ref(child)==ref(81936) and ref(ref(child)+8)==ref(root),
         'Class and metaclass hierarchy')
    for cls,name,selectors in [(root,'BoltRoot',['load','probe:','bias:']),
                               (child,'BoltChild',['load','probe:'])]:
        ro=ref(ref(cls)+32)
        need(string(data,ref(ro+24))==name and string(data,ref(ref(cls+32)+24))==name,'Class name')
        methods=ref(ro+32)
        need(u32(data,methods)==0x8000000c and u32(data,methods+4)==len(selectors),'Relative methods')
        for i,selector in enumerate(selectors):
            row=methods+8+i*12
            imp=relative(row+8)
            need(text<=imp<=text+size-4 and imp%4==0 and string(data,ref(relative(row)))==selector,
                 'Class selector')
            need(string(data,relative(row+4))==('v16@0:8' if selector=='load' else 'i20@0:8i16'),
                 'Method signature')
            need(f'0x{imp:08X}  +[{name} {selector}]' in listing,'Method disagreement')
    disassembly=subprocess.check_output([tools/'llvm-objdump','-d',path],text=True)
    for symbol,count in [('_objc_msgSend',3),('_objc_msgSendSuper2',1)]:
        calls=re.findall(r'\bbl\s+0x[0-9a-f]+ <'+symbol+r'>',disassembly)
        need(len(calls)==count,'Unexpected call count for '+symbol)
    return entry,records


def link(lab,out,here,cc,ld,call,system):
    flags=['-fvisibility=hidden','-I',lab/'hakios/tools/qemu-init']
    cc(here/'class_runtime.c','class_runtime.o',*flags)
    layout=None
    builds=[]
    for name,extra,bad in BUILDS:
        file='Obj'+name+'.dylib'
        cc(here/'classes.m','classes.o',*flags,f'-DEXTRA={extra}',f'-DBAD_LOAD={bad}')
        call(*ld,'-L.','-lSystem','-dylib','-install_name',LIB,'classes.o','class_runtime.o','-o',file)
        data=(out/file).read_bytes()
        current=inspect(out/file,lab/'bin',system)
        if layout is None: layout=current
        need(layout==current,'Class layout changed')
        builds.append((len(data),zlib.crc32(data)))
    need(len(set(builds))==len(BUILDS),'Identical class fixtures')
    entry,records=layout
    lines=[f'#define CLASS_ENTRY {entry}u','static const ClassBuild class_builds[]={']
    lines.extend(f'    {{{size}u,{crc}u}},' for size,crc in builds)
    lines+=['};','static const ClassSlot class_slots[]={']
    for site,(target,tag,raw) in sorted(records.items()):
        lines.append(f'    {{{site}u,{target}u,{tag}u,{raw}ULL}},')
    (out/'class_plan.h').write_text('\n'.join(lines)+'\n};\n')
    return ['-needed_library','ObjBase.dylib']


def scenarios():
    def case(file,code):
        files={'libProbe.dylib':'libProbe2.dylib'}
        if file: files['libObjProbe.dylib']=file
        steps=['DYN resolved original']
        if code in (57,59,133):
            steps+=['DYN 31 class rebases','DYN two classes registered','DYN Root +load']
            if code==133: steps.append('DYN Child invalid state')
            else:
                steps+=['DYN Child +load','DYN override super and inheritance',
                        'DYN 10 binds 202 rebases read-only']
        return files,code,steps
    return {'base':case('ObjBase.dylib',57),'changed':case('ObjChanged.dylib',59),
            'badload':case('ObjBadLoad.dylib',133),'missing':case(None,130),
            'wrong':case('libProbe6.dylib',131)}
