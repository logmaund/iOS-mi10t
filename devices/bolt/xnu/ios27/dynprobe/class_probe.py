"""Check and package the fixed two-class ARM64e fixture."""
import json, re, struct, subprocess, zlib
from profiles import compare, decode, imports, macho, need
from audit import cut, string, u32

LIB='/usr/lib/libObjProbe.dylib'
CLEANUP_BUILDS=[('Promote',2,0),('Release',2,1),('Race',2,2),('Early',2,3)]
TLS_BUILDS=[('Main',2,0),('Worker',2,1),('Race',2,2),('Foreign',2,3),('Early',2,4)]
THREAD_BUILDS=[('Worker',2,0),('Main',2,1),('Race',2,2),('Short',2,3)]
POOL_BUILDS=[('Base',2,0),('Changed',4,0),('Held',2,3),('Early',2,4)]
OBJECT_BUILDS=[('Base',2,0),('Changed',4,0),('Declined',2,1),('Held',2,2)]
BUILDS=[('Base',2,0),('Changed',4,0),('BadLoad',2,1)]

VARIANTS={'objc':BUILDS,'objects':OBJECT_BUILDS,'pools':POOL_BUILDS,'threads':THREAD_BUILDS,'tls':TLS_BUILDS,'cleanup':CLEANUP_BUILDS}


def compile_flags(suite):
    need(suite in VARIANTS,'Unknown class suite')
    flags=[] if suite=='objc' else ['-DOBJECT_TEST']
    if suite=='pools': flags.append('-DPOOL_TEST')
    if suite in ('threads','tls','cleanup'): flags.append('-DTHREAD_TEST')
    if suite=='tls': flags.append('-DTLS_TEST')
    if suite=='cleanup': flags.append('-DCLEANUP_TEST')
    return flags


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


def inspect(path,tools,system,suite):
    objects=suite!='objc'
    cleanup=suite=='cleanup'
    tls=suite in ('tls','cleanup')
    descriptors={0x100a0+24*i:off for i,off in enumerate((0,16,8,17) if cleanup else (0,))} if tls else {}
    destructor=suite in ('pools','threads','tls','cleanup')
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
            if tls and name in (b'__thread_vars',b'__thread_data'):
                kind=0x13 if name==b'__thread_vars' else 0x11
                need(u32(row,64)&0xff==kind and u32(row,48)==start and start+n<=fileoff+length,
                     'Darwin TLS section type or file extent')
            if cleanup and name==b'__thread_bss':
                need((u32(row,64)&0xff)==0x12,'TLS zero fill')
            sections[name]=(start,n)
    need(sections[b'__objc_classlist']==(32768,16) and sections[b'__objc_nlclslist']==(32784,16)
         and sections[b'__objc_classrefs']==(81920,16) and sections[b'__objc_superrefs']==(81936,16 if objects else 8)
         and sections[b'__objc_data']==(65536,160),'Class section layout')
    text,size=sections[b'__text']
    need(text==16384 and size<=16384,'Code extent')
    need(len(compare(path))==(15+len(descriptors) if objects else 13),'Authenticated metadata')
    auth=decode(data)
    symbols=subprocess.check_output([tools/'llvm-nm','-n',path],text=True)
    entry=int(re.search(r'^([0-9a-f]+) t _run_probe$',symbols,re.M)[1],16)
    need(text<=entry<=text+size-4 and entry%4==0,'Class test entry')
    if tls:
        template=struct.pack('<4I',1,0,2,0) if cleanup else struct.pack('<I',0x504f4f4c)+bytes(108)
        start=0x100a0+24*len(descriptors)
        need(sections[b'__thread_vars']==(0x100a0,start-0x100a0) and
             sections[b'__thread_data']==(start,len(template)) and
             (not cleanup or sections[b'__thread_bss']==(start+16,2)),
             'Darwin TLV descriptor and template')
        need(all(cut(data,site+8,16)==struct.pack('<QQ',0,offset) for site,offset in descriptors.items())
             and cut(data,start,len(template))==template,'TLS initial values')
        resolver=int(re.search(r'^([0-9a-f]+) t __tlv_bootstrap$',symbols,re.M)[1],16)
        need(text<=resolver<=text+size-4 and not resolver%4,'TLS resolver')
        need(all(auth.get(site)==(('rebase','IA',0,0),resolver,False) for site in descriptors),
             'TLS resolver reference')
    listing=subprocess.check_output(['/usr/bin/dyld_info','-fixups','-objc',path],text=True)
    records={}
    common,length=sections[b'__common']
    for site,kind,target in re.findall(r'\s(0x\w+)\s+(auth-rebase|rebase)\s+(0x\w+)',listing):
        site,target=int(site,16),int(target,16)
        need(32768<=site<(81952 if objects else 81944) and site%8==0 and site not in records,'Class fixup')
        raw=struct.unpack_from('<Q',data,site)[0]
        tag=0
        if kind=='auth-rebase':
            (_,key,ad,tag),expected,weak=auth.pop(site)
            need(not weak and target==expected,'Metadata target')
            if site in descriptors:
                need((key,ad,tag,target)==('IA',0,0,resolver),'TLS resolver policy')
            else:
                need(key=='DA' and ad==1 and tag in (0xc310,0x6ae1,0xb5ab,0x61f8),'Metadata policy')
        else:
            need(raw>>62==0 and raw&((1<<51)-1)==target,'Plain rebase')
        need(16384<=target<common+length,'Fixture target')
        records[site]=(target,tag,raw)
    need(len(records)==(42+len(descriptors) if destructor else 41 if objects else 31) and not auth,'Fixup count')

    def ref(site): return records[site][0]
    def relative(site): return site+struct.unpack_from('<i',data,site)[0]
    root,child=ref(32768),ref(32776)
    need((root,child)==(ref(32784),ref(32792))==(ref(81920),ref(81928)) and
         ref(child+8)==root and ref(child)==ref(81944 if objects else 81936) and ref(ref(child)+8)==ref(root),
         'Class and metaclass hierarchy')
    if objects:
        need(ref(81936)==child and sections[b'__objc_ivar']==(81952,8),'Instance super reference')
        need(u32(data,ref(root+32)+8)==12 and u32(data,ref(child+32)+8)==12,'Instance sizes')
        ivars=ref(ref(root+32)+48)
        need((u32(data,ivars),u32(data,ivars+4))==(32,2),'Ivar count')
        for i,(name,offset,width) in enumerate([('isa',0,8),('value',8,4)]):
            row=ivars+8+i*32
            need(string(data,ref(row+8))==name and ref(row)==81952+4*i and
                 u32(data,ref(row))==offset and u32(data,row+28)==width,'Ivar layout')
    lists=[(root,'BoltRoot','+',['load','probe:','bias:']),(child,'BoltChild','+',['load','probe:'])]
    if objects:
        selectors=['probe:','bias:']+(['dealloc'] if destructor else [])
        lists.extend([(root,'BoltRoot','-',selectors),(child,'BoltChild','-',['probe:'])])
    for cls,name,kind,selectors in lists:
        ro=ref((ref(cls) if kind=='+' else cls)+32)
        need(string(data,ref(ro+24))==name and string(data,ref(ref(cls+32)+24))==name,'Class name')
        methods=ref(ro+32)
        need(u32(data,methods)==0x8000000c and u32(data,methods+4)==len(selectors),'Relative methods')
        for i,selector in enumerate(selectors):
            row=methods+8+i*12
            imp=relative(row+8)
            need(text<=imp<=text+size-4 and imp%4==0 and string(data,ref(relative(row)))==selector,
                 'Class selector')
            need(string(data,relative(row+4))==('v16@0:8' if selector in ('load','dealloc') else 'i20@0:8i16'),
                 'Method signature')
            need(f'0x{imp:08X}  {kind}[{name} {selector}]' in listing,'Method disagreement')
    disassembly=subprocess.check_output([tools/'llvm-objdump','-d',path],text=True)
    calls_expected=[('_objc_msgSend',3),('_objc_msgSendSuper2',2 if objects else 1)]
    if cleanup:
        for name in ('outer','inner'):
            body=disassembly.split(f'<__ZL12{name}_recordv>:',1)[1].split('\n\n',1)[0]
            need(body.count('blraaz')==4 and '<__tlv_atexit>' in body,'Thread-local guard and registration')
        calls_expected.extend([('_class_createInstance',1),('_participate',1),('_touch_records',2),
                               ('__tlv_atexit',2),('_on_exit_record',1),('_finish_thread',2),
                               ('_queue_final',1),('_check_round',1),('_announce',7),
                               ('_objc_storeWeak',1),('_objc_loadWeakRetained',2),('_objc_storeStrong',5)])
    elif tls:
        accessor=disassembly.split('<_current_pools>:',1)[1].split('\n\n',1)[0]
        need('blraaz' in accessor,'Expected authenticated TLV call')
        calls_expected.extend([('_class_createInstance',2),('_participate',2),('_pool_stage',2),
                               ('_begin_local',1),('_end_local',1),('_defer_release',2),
                               ('_objc_autoreleasePoolPush',2),('_objc_autoreleasePoolPop',2),
                               ('_objc_storeWeak',2),('_objc_loadWeakRetained',7),
                               ('_objc_destroyWeak',2),('_objc_storeStrong',4)])
    elif suite=='threads':
        calls_expected.extend([('_class_createInstance',1),('_participate',2),('_sync_phase',4),
                               ('_launch_worker',1),('_collect_worker',1),('_sync_batch',1),
                               ('_objc_storeWeak',1),('_objc_loadWeakRetained',3),('_objc_storeStrong',4)])
    elif suite=='pools':
        calls_expected.extend([('_class_createInstance',2),('_pool_checkpoint',4),('_defer_release',2),
                               ('_objc_autoreleasePoolPush',2),('_objc_autoreleasePoolPop',2),
                               ('_objc_storeWeak',4),('_objc_loadWeakRetained',10),('_objc_destroyWeak',3),
                               ('_objc_storeStrong',7)])
    elif objects:
        calls_expected.extend([('_class_createInstance',2),('_checkpoint',4),('_objc_storeStrong',6)])
    for symbol,count in calls_expected:
        calls=re.findall(r'\bbl\s+0x[0-9a-f]+ <'+symbol+r'>',disassembly)
        need(len(calls)==count,'Unexpected call count for '+symbol)
    return entry,records


def link(lab,out,here,cc,ld,call,system,suite):
    flags=['-fvisibility=hidden','-I',lab/'hakios/tools/qemu-init',*compile_flags(suite)]
    arc=[]
    if suite!='objc':
        unit={'objects':'lifetime.m','pools':'pools.m','threads':'thread_client.m','tls':'tls_client.m','cleanup':'cleanup_client.m'}[suite]
        options=[] if suite=='objects' else ['-fno-exceptions','-fno-objc-exceptions']
        cc(here/unit,'lifetime.o',*flags,'-O0','-fobjc-arc',*options)
        arc=['lifetime.o']
        if suite=='tls':
            cc(here/'tls_storage.c','tls_storage.o',*flags)
            arc.append('tls_storage.o')
        if suite=='cleanup':
            cc(here/'exit_storage.cpp','exit_storage.o',*flags,'-std=c++17','-fno-rtti','-fno-exceptions')
            arc.append('exit_storage.o')
        reloc=subprocess.check_output([lab/'bin/llvm-objdump','-r',out/'lifetime.o'],text=True)
        refs={'objects':[('_objc_retain',1),('_objc_msgSend',7)],
              'pools':[('_objc_release',10),('_objc_msgSend',8)],
              'threads':[('_objc_release',2),('_objc_msgSend',2)],
              'cleanup':[('_objc_release',1),('_objc_msgSend',2)],
              'tls':[('_objc_release',7),('_objc_msgSend',6)]}[suite]
        for symbol,count in refs:
            need(len(re.findall('ARM64_RELOC_GOT_LOAD_PAGE21 +'+symbol+'$',reloc,re.M))==count,
                 'ARC object references '+symbol)
    cc(here/'class_runtime.c','class_runtime.o',*flags)
    layout=None
    builds=[]
    variants=VARIANTS[suite]
    for name,extra,mode in variants:
        file='Obj'+name+'.dylib'
        cc(here/'classes.m','classes.o',*flags,f'-DEXTRA={extra}',f'-DBAD_LOAD={mode if suite=="objc" else 0}',f'-DTEST_MODE={mode}')
        call(*ld,'-L.','-lSystem','-dylib','-install_name',LIB,'classes.o',*arc,'class_runtime.o','-o',file)
        data=(out/file).read_bytes()
        current=inspect(out/file,lab/'bin',system,suite)
        if layout is None: layout=current
        need(layout==current,'Class layout changed')
        builds.append((len(data),zlib.crc32(data)))
    need(len(set(builds))==len(builds),'Identical class fixtures')
    entry,records=layout
    lines=[f'#define CLASS_ENTRY {entry}u','static const ClassBuild class_builds[]={']
    if suite in ('tls','cleanup'):
        lines.insert(0,f'#define TLS_ENTRY {records[0x100a0][0]}u')
    lines.extend(f'    {{{size}u,{crc}u}},' for size,crc in builds)
    lines+=['};','static const ClassSlot class_slots[]={']
    for site,(target,tag,raw) in sorted(records.items()):
        lines.append(f'    {{{site}u,{target}u,{tag}u,{raw}ULL}},')
    (out/'class_plan.h').write_text('\n'.join(lines)+'\n};\n')
    return ['-needed_library','Obj'+variants[0][0]+'.dylib']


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


def object_scenarios():
    start=['DYN resolved original','DYN 41 object rebases','DYN two classes registered',
           'DYN Root +load','DYN Child +load','DYN override super and inheritance']
    alias=['DYN two objects and one retained alias']
    success=alias+['DYN alias is sole child owner','DYN root freed while child live',
                   'DYN child freed','DYN instance dispatch and ARC balanced',
                   'DYN 10 binds 202 rebases read-only']
    def case(name,code,steps):
        return ({'libProbe.dylib':'libProbe2.dylib','libObjProbe.dylib':'Obj'+name+'.dylib'},
                code,start+steps)
    return {'base':case('Base',57,success),'changed':case('Changed',59,success),
            'declined':case('Declined',140,['DYN second allocation declined','DYN allocation rollback clean']),
            'held':case('Held',143,alias+['DYN extra owner detected and cleaned up'])}


def pool_scenarios():
    start=['DYN resolved original','DYN 42 pool rebases','DYN two classes registered',
           'DYN Root +load','DYN Child +load','DYN override super and inheritance',
           'DYN two pools three weak slots']
    normal=['DYN child dealloc','DYN inner weak nil outer and moved live','DYN root dealloc',
            'DYN all weak slots nil','DYN dealloc and pool ownership balanced',
            'DYN 10 binds 202 rebases read-only']
    def case(name,code,steps):
        return ({'libProbe.dylib':'libProbe2.dylib','libObjProbe.dylib':'Obj'+name+'.dylib'},
                code,start+steps)
    return {'base':case('Base',57,normal),'changed':case('Changed',59,normal),
            'held':case('Held',57,['DYN strong owner outlives inner pool',*normal]),
            'early':case('Early',150,['DYN child dealloc','DYN root dealloc',
                                     'DYN early return drained both pools'])}


def thread_scenarios():
    start=['DYN resolved original','DYN 42 thread rebases','DYN two classes registered',
           'DYN Root +load','DYN Child +load','DYN override super and inheritance',
           'DYN two XNU thread IDs and seven batch barriers','DYN one dealloc and two nil reads']
    def case(name,event,code=57):
        steps=start+['DYN '+event]
        if code==57:
            steps+=['DYN 1024 updates 1026 promotions 1027 releases','DYN 10 binds 202 rebases read-only']
        return ({'libProbe.dylib':'libProbe2.dylib','libObjProbe.dylib':'Obj'+name+'.dylib'},code,steps)
    return {'worker':case('Worker','worker released last'),
            'main':case('Main','main released last'),
            'race':case('Race','unordered final releases'),
            'short':case('Short','short count rejected',173)}


def tls_scenarios():
    start=['DYN resolved original','DYN 43 TLS rebases','DYN two classes registered',
           'DYN Root +load','DYN Child +load','DYN override super and inheritance',
           'DYN two distinct TLS blocks and pool stacks']
    end=['DYN four deallocs on owning threads and two TLS cleanups','DYN 10 binds 202 rebases read-only']
    def case(name,event):
        return ({'libProbe.dylib':'libProbe2.dylib','libObjProbe.dylib':'Obj'+name+'.dylib'},
                57,start+['DYN '+event]+end)
    return {'main':case('Main','main inner first worker outer first'),
            'worker':case('Worker','worker inner first main outer first'),
            'race':case('Race','unordered pool drains'),
            'foreign':case('Foreign','both foreign pool tokens rejected'),
            'early':case('Early','worker returned early main pools intact')}


def cleanup_scenarios():
    start=['DYN resolved original','DYN 46 cleanup rebases','DYN two classes registered',
           'DYN Root +load','DYN Child +load','DYN override super and inheritance',
           'DYN four C++ TLS destructors in reverse order on owning threads',
           'DYN worker deferred release and two cleared TLS blocks',
           'DYN worker stack reclaimed five pages']
    end=['DYN one destruction per object and balanced references','DYN 10 binds 202 rebases read-only']
    def case(name,event):
        return ({'libProbe.dylib':'libProbe2.dylib','libObjProbe.dylib':'Obj'+name+'.dylib'},
                57,start+['DYN '+event]+end)
    return {'promote':case('Promote','128 promotions survived owner release'),
            'release':case('Release','128 nil loads inside dealloc'),
            'race':case('Race','128 unordered weak loads and final releases'),
            'early':case('Early','early return released last owner and reader saw nil')}
