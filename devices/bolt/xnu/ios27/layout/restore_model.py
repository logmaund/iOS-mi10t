"""Relocate the 24A446 restore cache sweep and its file manager wrappers."""
import hashlib,json,struct,subprocess
from inventory import audit
from frameworks import need
from entry_model import branch,page,resolve,export,OBJC
from method_index import method_lists,method_entries
from path_model import FILES as PATH_FILES,FOUNDATION,SEARCH

PREFIXES=('com.apple.springboard-imagecache','SpringBoardIconCache',
          'com.apple.SpringBoard.notificationCenterLinen','com.apple.SpringBoard.folderSwitcherLinen',
          'com.apple.springboard.newsstand')
TARGETS=(PREFIXES[0],PREFIXES[1]+'.data',PREFIXES[2]+'-x',PREFIXES[3],PREFIXES[4]+'.test')
KEEP=('springboardiconcache','XSpringBoardIconCache','com.apple.SpringBoard.newsstand',
      *(f'keep{i}' for i in range(10)))
FILES=dict(PATH_FILES)
for home in ('new','mobile','other','invalid'):
    for name in (*TARGETS,*KEEP):
        FILES[f'var/{home}/Library/Caches/{name}']=b'cache fixture\n'

PINS={
    'main':(431,'80782b457869964e28445b5eaf7f06f03106e5a00cbf233546cb318b3958f250'),
    'default':(47,'b0b2bffbcfd29c2867ed1aee13ae9d07fff5033bbac01f8f8f5bf575cfd2e4ef'),
    'make':(10,'2417b554848e9cde7841ce1b467ab2910e828615563a108f6d2ceefb46c23a2b'),
    'init':(36,'cc26227775af6acc445935a04b1a30b09be561ba27e78f526e9f3678580606ea'),
    'list':(15,'b45736af97d0f580c719aa320b914892e1f47d31d7ced3112e5033d7c41369d0'),
    'remove':(5,'8be532c24556cd1e66b8397aa96413e8832eeb4dad00d5173a7ae47635bf291d'),
    'compare':(31,'7339c0946966ac502bfd7c30b93cdb0f7fb69757a59498f594dbc21903a4a430'),
}


def inspect(lab,report):
    folder=lab/'storage-lab/userspace'
    c=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    low=c.maps[0][0]
    def u(a): return audit.u32(c.read(a,4),0)
    def q(a): return struct.unpack('<Q',c.read(a,8))[0]
    def ptr(a): return low+(q(a)&0x3ffffffff)
    def string(a): return audit.string(c.read(a,192),0)
    def pair(a,scale=1): return page(a,u(a))+(u(a+4)>>10&4095)*scale
    def target(a): return branch(a,u(a))
    def call(a,image,sym):
        addr=export(c,image,sym)
        need(resolve(c,a,u(a))==addr,'File manager call '+sym)
        return addr
    def selector(pc,name):
        stub=target(pc)
        need(u(stub)&0x9f00001f==0x90000001 and u(stub+4)&0xffc003ff==0x91000021 and
             u(stub+8)>>26==5 and string(pair(stub))==name,'File manager selector '+name)
    ranges,b={},{}
    def code(key,addr):
        count,digest=PINS[key]
        raw=c.read(addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,'File manager source '+key)
        ranges[key]=[addr,len(raw),audit.mix(audit.SEED,raw)]
        b[key]=struct.unpack('<%dI'%count,raw)
        return addr
    main=code('main',report['sb_entry']['entry'])
    with c.base.open('rb') as f:
        f.seek(464)
        strings=low+q(low+struct.unpack('<Q',f.read(8))[0]+48)
    def ro(cls): return ptr(cls+32)&~7
    def methods(cls):
        return {string(strings+s):t+16+i*12+delta
                for _,t in method_lists(c,ptr(ro(cls)+32),len(c.images))
                for i,(s,_,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(c,t)))}
    fm=ptr(pair(main+291*4,8))
    need(string(ptr(ro(fm)+24))=='NSFileManager' and u(ro(fm)+8)==32,'Manager class')
    getter=code('default',methods(ptr(fm))['defaultManager'])
    make=code('make',pair(getter+76))
    init=code('init',methods(fm)['init'])
    listing=code('list',methods(fm)['contentsOfDirectoryAtPath:error:'])
    remove=code('remove',methods(fm)['removeItemAtPath:error:'])
    need(pair(getter+104,8)==pair(getter+164) and pair(getter+120,8)==pair(make+24,8)
         and q(pair(getter+60,8))==0xc0000000 and q(pair(getter+88)+8)==40,'Manager once')
    need(ptr(pair(init+36,8))==fm and string(pair(init+48))=='init' and
         string(ptr(ro(pair(init+72))+24))=='_NSFileManagerBridge','Manager initialization')
    for a in (getter+16,getter+132,init+20,init+100):
        need(ptr(pair(a,8))==ptr(pair(main+48,8)),'Manager guard')
    call(make+16,OBJC,'_objc_allocWithZone')
    selector(make+20,'init')
    selector(init+88,'initWithFileManager:')
    selector(listing+56,'contentsOfDirectoryAtPath:error:')
    selector(remove+8,'removeItemAtPath:error:')
    call(main+329*4,FOUNDATION,SEARCH)
    for i,s in [(293,'defaultManager'),(305,'localDefaults'),(324,'initWithObjects:'),
                (333,'objectAtIndex:'),(344,'contentsOfDirectoryAtPath:error:'),(388,'hasPrefix:'),
                (392,'stringByAppendingPathComponent:'),(398,'removeItemAtPath:error:'),
                (428,'compareBuildVersionString:withPrecision:')]:
        selector(main+i*4,s)
    for i in (350,373,407,419): selector(main+i*4,'countByEnumeratingWithState:objects:count:')
    for i,s in zip((322,318,316,313,311,423),(*PREFIXES,'14A9999')):
        a=pair(main+i*4)
        need(q(a+24)==len(s) and string(ptr(a+16))==s,'Restore literal '+s)
    build=ptr(pair(main+162*4,8))
    cmp=code('compare',methods(build)['compareBuildVersionString:withPrecision:'])
    need(ptr(pair(cmp+28,8))==build,'Comparison receiver')
    selector(cmp+56,'initWithString:')
    selector(cmp+84,'compareBuildVersion:withPrecision:')
    return ranges,b


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['restore'],'Restore inputs changed')
    base=arch=='baseline'
    trap,nop=0xd4200000,0xd503201f
    def frame(key,ret):
        w=list(b[key])
        if base:
            need(w[0]==0xd503237f and w[ret] in (0xd50323ff,0xd65f0fff),'Manager frame '+key)
            w[0]=nop
            w[ret]=0xd65f03c0 if w[ret]==0xd65f0fff else nop
        return w
    main,calls,refs=parts['_lab_sb_prefix']
    need(len(main)==281 and calls.pop(280)=='_lab_same_boot' and b['main'][48]==b['main'][304],
         'Restore branch boundary')
    w=[*main,*b['main'][281:],*([trap]*15)]
    # A match skips the sweep. Capture x21 as in the previous checkpoint.
    w[280]=0x14000000|(444-280)
    w[444:446]=[b['main'][289],0x94000000]
    # Debug logging and mutation exceptions are unsupported. Trap if requested.
    w[288]=0x35000000|((260-288)&0x7ffff)<<5
    w[361]=w[384]=trap
    # Keep the original B.EQ at 430. Observe each outcome and stop before
    # the migration-specific paths, without entering the matching shortcut.
    for i in (431,442):
        w[i:i+2]=[0x94000000,0x14000000|(446-i-1)]
    calls.update({283:'_lab_path_log',284:'_lab_phold',287:'_lab_sweep_log',290:'_lab_pdrop19',
                  293:'_lab_default_manager',294:'_lab_fm_hold',297:'_lab_vhold8',300:'_lab_vhold8',
                  302:'_lab_fm_hold19',305:'_lab_send_local',306:'_objc_claimAutoreleasedReturnValue',
                  310:'_lab_array_alloc',324:'_lab_prefix_array',329:SEARCH,330:'_lab_phold',
                  333:'_lab_path_index',334:'_lab_phold',336:'_lab_pdrop19',344:'_lab_fm_list',
                  345:'_lab_list_hold',350:'_lab_enumerate',368:'_lab_list_hold8',373:'_lab_enumerate',
                  388:'_lab_has_prefix',392:'_lab_cache_path',393:'_lab_phold',398:'_lab_fm_remove',
                  399:'_lab_pdrop25',407:'_lab_enumerate',410:'_lab_list_drop23',419:'_lab_enumerate',
                  422:'_lab_list_drop19',428:'_lab_compare_previous',431:'_lab_modern',442:'_lab_legacy',
                  445:'_lab_same_boot'})
    refs.update({47:('_lab_defaults_class',24,'restore_locals'),291:('_lab_fm_class',8,0),
                 308:('_lab_array_class',8,0),423:('_lab_threshold',2,None)})
    for n,(i,reg) in enumerate([(322,2),(318,9),(316,8),(313,10),(311,8)]):
        refs[i]=(f'_lab_prefix{n}',reg,None)
    parts['_lab_sb_prefix']=(w,calls,refs)
    getter=frame('default',40)
    if base: getter[13]=getter[21]=nop
    getter[46]=trap
    parts['_lab_default_manager']=(getter,{44:'_lab_fm_once_f' if base else '_dispatch_once'},
        {4:('_lab_guard_cell',8,8),9:('_lab_stack_class',16,16),15:('_lab_block_flags',9,'flags'),
         19:('_lab_fm_make',16,None),22:('_lab_descriptor',8,None),26:('_lab_fm_token',8,8),
         30:('_lab_fm',8,0),33:('_lab_guard_cell',9,9),41:('_lab_fm_token',0,None)})
    parts['_lab_fm_make']=(frame('make',9),{4:'_lab_fm_alloc',5:'_lab_fm_init'},
                                {6:('_lab_fm',8,'store_arg64')})
    init=frame('init',34)
    init[35]=trap
    parts['_lab_fm_init']=(init,{15:'_lab_fm_super',20:'_lab_bridge_alloc',22:'_lab_bridge_init'},
        {5:('_lab_guard_cell',8,8),9:('_lab_fm_class',8,8),12:('_lab_init_name',8,'add1'),
         18:('_lab_bridge_type',0,None),25:('_lab_guard_cell',9,9)})
    parts['_lab_fm_list']=([*frame('list',10),trap],{14:'_lab_directory'},{})
    parts['_lab_fm_remove']=(b['remove'],{2:'_lab_unlink_cache'},{})
    parts['_lab_compare_threshold']=(frame('compare',30),
        {9:'_lab_vhold2',12:'_lab_threshold_alloc',14:'_lab_build_init',16:'_lab_vdrop22',
         21:'_lab_build_compare',25:'_lab_vdrop21'},{7:('_lab_build_class',8,21)})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in ranges.values())
    return '#define LAB_RESTORE 1\nstatic const uint64_t restore_ranges[][3]={\n'+rows+'};\n'


def lines():
    return ['LIBKERNEL SB restore NSFileManager 1 creation, 3 requests, 1 matching boot skipped',
            'LIBKERNEL SB restore 3 cache scans, 6 batches, 54 entries, 270 prefix checks',
            'LIBKERNEL SB restore 15 removals, 39 preserved, 18 untouched, 1 legacy, 2 other']


def continuation(c,entry,result):
    branches=result['restore_branches']
    need(branches['mismatch']['word']==281,'Restore decision')
    branches['mismatch'].update(executed=True,stop=431,manager='NSFileManager',prefixes=list(PREFIXES),
                                threshold='14A9999',provider='guest RAM disk cache fixtures')
    def word(i): return audit.u32(c.read(entry+4*i,4),0)
    def ptr(a): return c.maps[0][0]+(struct.unpack('<Q',c.read(a,8))[0]&0x3ffffffff)
    def owner(i):
        a=page(entry+4*i,word(i))+8*(word(i+1)>>10&4095)
        return audit.string(c.read(ptr((ptr(ptr(a)+32)&~7)+24),96),0)
    def send(i):
        stub=branch(entry+4*i,word(i))
        x,y,z=struct.unpack('<3I',c.read(stub,12))
        need((x&0x9f00001f)==0x90000001 and (y&0xffc003ff)==0x91000021 and z>>26==5,
             'Restore continuation stub')
        return audit.string(c.read(page(stub,x)+(y>>10&4095),96),0)
    need(word(430)==0x54000180 and word(432)==0xb4002d33 and word(438)==0x34002c40,
         'Restore continuation targets')
    need(owner(445)=='BSPathProviderFactory' and owner(793)=='SBFMappedImageCache','Restore services')
    pending={447:'pathProviderForCurrentContainer',452:'pathProviderForSystemContainerForCurrentProcess',
             795:'systemAppPersistenteCache',799:'removeAllImagesWithCompletion:',
             1075:'setLastSystemBuildVersion:',1129:'writeToFile:atomically:encoding:error:',
             1168:'moveItemAtPath:toPath:error:',1177:'setLastRestoreIdentifier:'}
    for i,name in pending.items(): need(send(i)==name,'Later restore selector '+name)
    result['restore_continuations']=dict(legacy=442,other=431,executed=False,
        selectors=[dict(word=i,selector=s) for i,s in pending.items()])


def verify_inputs(lab,work,report):
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['restore'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='File manager source '+key,'Unexpected manager control failure '+str(exc))
            else: raise AssertionError('Accepted changed manager input '+key)
    for arch in ('baseline','experimental'):
        image=work/arch/'vm/root.img'
        listing=subprocess.check_output(['7zz','l','-tapfs','-slt',image],text=True)
        found=[s[7:] for s in listing.splitlines() if s.startswith('Path = var/') and '/Caches/' in s]
        need(sorted(found)==sorted(set(FILES)-set(PATH_FILES)),'Restore file fixtures')
        for home in ('mobile','other','invalid','new'):
            names=[s.split('/')[-1] for s in found if s.startswith('var/'+home+'/')]
            need(sorted(n for n in names if n.startswith(PREFIXES))==sorted(TARGETS),'Prefix oracle')
    print('PASS guest cache fixtures and',len(report['restore']),'altered file manager ranges rejected')
