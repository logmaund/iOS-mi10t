"""Bounded 24A446 startup, boot defaults, system version and build comparisons."""
import hashlib,json,plistlib,struct,subprocess
from inventory import audit
from frameworks import need
from entry_model import branch,page,resolve,export,OBJC
from method_index import method_lists,method_entries
from sqlite_model import CF
from defaults_model import SBF
from language_model import DISPATCH

PATH='/System/Library/CoreServices/SystemVersion.plist'
PINS={
    'main':(196,'808bf1964dabeeeb1998705b20e130bd01ac58a9206012e2a10300261f0f0dec'),
    'boot':(42,'50f12bc23f2473e834b608047460a4e67ac1d213a246a943528a6bb04ec86c80'),
    'make':(21,'b2cd2f6f0c46497153be2e7905892fea597cfb4bb04253ba782a9d49a60b54bf'),
    'bind':(36,'e6a72fc44b2f085a54af7a86c0b2084fd4b149a55b91b06a09fcef23f38bb0bd'),
    'copy':(19,'9054ef3e4f1804d4606a74827a0b0eea0f44294391587b0502e6ce9228842810'),
    'once':(5,'c365af5bb54cb8eb619baee18f3efa4fafb33bdd03fed5f840d15c8727609c27'),
    'create':(20,'6bbac645acf67edfd600cc61b0fa59611d79b977b3ecacddad8d2798bd41cf69'),
    'init':(138,'0849d53e6fe2e4b5e16ea9598ca543084280b5026b3eb88eb4422b277276cb64'),
    'access':(10,'ca5db8dc29d6960affb3df596945769a3300c339750cbde4e5b981a66665c6e5'),
    'destroy':(20,'fe40a9dea20c2619b51869a008bbeda5a802b10e3a7e1ad063f595835e4ff87d'),
    'compare':(85,'6fee2f2bdb25e01a9681a6e3332d454044a469f955285f9456f59b723c018ed6'),
}


def system_plist(lab):
    data=subprocess.check_output(['7zz','x','-tapfs','-so',lab/'ios-inputs/24A446/images/system.dmg',PATH[1:]])
    need(hashlib.sha256(data).hexdigest()=='f18ffebae5b50b011049830351f6e2da118f6f6238af4e4b64b9773cb8daf7f3',
         'Unexpected SystemVersion.plist')
    fields=plistlib.loads(data)
    need([fields[k] for k in ('ProductName','ProductVersion','ProductBuildVersion')]==
         ['iPhone OS','27.0.1','24A446'],'Unexpected iOS version')
    return data.decode('ascii')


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
        need(resolve(c,a,u(a))==addr,'Version call '+sym)
        return addr
    def selector(pc,name):
        stub=target(pc)
        need(u(stub)&0x9f00001f==0x90000001 and u(stub+4)&0xffc003ff==0x91000021 and
             u(stub+8)>>26==5 and string(pair(stub))==name,'Version selector '+name)
    def dispatch(pc,symbol):
        stub=target(pc)
        need(ptr(pair(stub))==export(c,DISPATCH,symbol) and
             (u(stub+8),u(stub+12))==(0xf9400230,0xd71f0a11),'Version dispatch '+symbol)
    def block(a):
        need(u(a+8)==0x50000000 and not u(a+12) and q(ptr(a+24)+8)==32,'Version global block')
        return ptr(a+16)
    ranges,b={},{}
    def code(key,addr):
        count,digest=PINS[key]
        raw=c.read(addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,'Version source '+key)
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
    local=export(c,SBF,'_OBJC_CLASS_$_SBLocalDefaults')
    boot=code('boot',methods(local)['bootDefaults'])
    make=code('make',pair(boot+68))
    row=ptr(ro(local)+48)+8+6*32
    need(string(ptr(row+8))=='_lazy_bootDefaults' and ptr(row)==pair(boot+112,4)==pair(make+36,4)
         and u(ptr(row))==56 and pair(boot+96,8)==pair(boot+148),'Boot ivar or token')
    provider=ptr(pair(make+20,8))
    build=ptr(pair(main+162*4,8))
    for cls,name in [(provider,'SBBootDefaults'),(build,'SBFBuildVersion')]:
        need(string(ptr(ro(cls)+24))==name and u(ro(cls)+8)==48,'Version class '+name)
    bind=code('bind',methods(provider)['_bindAndRegisterDefaults'])
    for i,prop,key in [(9,'lastSystemBuildVersion','SBLastSystemVersion'),
                       (23,'lastRestoreIdentifier','SBLastRestoreIdentifier')]:
        need(string(pair(bind+i*4))==prop and string(ptr(pair(bind+(i+5)*4)+16))==key,'Binding '+prop)
        selector(bind+(i+2)*4,'stringWithUTF8String:')
        selector(bind+(i+11)*4,'_bindProperty:withDefaultKey:toDefaultValue:options:')
    for i,s in [(153,'localDefaults'),(156,'bootDefaults'),(171,'objectForKey:'),(176,'initWithString:'),
                (183,'lastSystemBuildVersion'),(188,'initWithString:'),(193,'lastRestoreIdentifier')]:
        selector(main+i*4,s)
    for i in (154,157,172,184,194): call(main+i*4,OBJC,'_objc_claimAutoreleasedReturnValue')
    for i in (164,180): call(main+i*4,OBJC,'_objc_alloc')
    need(string(ptr(ptr(ptr(pair(main+166*4,8)))+16))=='ProductBuildVersion','Build key')
    copy=code('copy',call(main+160*4,CF,'__CFCopySystemVersionDictionary'))
    once=code('once',target(copy+60))
    dispatch(once+16,'_dispatch_once')
    create=code('create',block(pair(once+8)))
    need(pair(copy,8)==pair(once) and pair(copy+16,8)==pair(create+60,8) and
         string(ptr(pair(create+28)+16))==PATH,'System version cache')
    methods_by_name=methods(build)
    init=code('init',methods_by_name['initWithString:'])
    need(ptr(pair(init+44,8))==build and string(pair(init+56))=='init' and q(pair(init+440)+24)==0,
         'Build superclass send and empty string')
    access=code('access',methods_by_name['stringRepresentation'])
    for i,key in enumerate(ACCESS):
        need(methods_by_name[key]==access+i*8,'Build access '+key)
    code('destroy',methods_by_name['.cxx_destruct'])
    compare=code('compare',methods_by_name['compareBuildVersion:withPrecision:'])
    for pc,table in [(init,INIT),(compare,COMPARE)]:
        for i,s in table.items(): selector(pc+i*4,s)
    return ranges,b


ACCESS=['stringRepresentation','majorBuildNumber','majorBuildLetterString','minorBuildNumber','minorBuildLetterString']
INIT={22:'letterCharacterSet',27:'rangeOfCharacterFromSet:',32:'length',40:'copy',46:'substringToIndex:',
      49:'integerValue',55:'substringWithRange:',58:'copy',65:'substringFromIndex:',69:'letterCharacterSet',
      74:'rangeOfCharacterFromSet:',83:'length',90:'substringWithRange:',93:'copy',100:'substringToIndex:',
      112:'copy',118:'substringFromIndex:',121:'integerValue'}
COMPARE={13:ACCESS[1],16:ACCESS[1],25:ACCESS[2],29:ACCESS[2],34:'caseInsensitiveCompare:',42:ACCESS[3],
         45:ACCESS[3],51:ACCESS[4],57:ACCESS[4],63:ACCESS[4],67:ACCESS[4],72:'caseInsensitiveCompare:'}

def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['version'],'Version inputs changed')
    base=arch=='baseline'
    def frame(key,ret,start=0):
        w=list(b[key])
        if base:
            need(w[start]==0xd503237f and w[ret] in (0xd50323ff,0xd65f0fff),'Version frame')
            w[start]=0xd503201f
            w[ret]=0xd65f03c0 if w[ret]==0xd65f0fff else 0xd503201f
        return w
    main,calls,refs=parts['_lab_sb_prefix']
    need(len(main)==152 and b['main'][48]==b['main'][152] and b['main'][163]==b['main'][179],
         'Version entry boundary')
    calls.update({153:'_lab_version_local',154:'_objc_claimAutoreleasedReturnValue',156:'_lab_send_boot',
                  157:'_objc_claimAutoreleasedReturnValue',159:'_objc_release_x19',160:'__CFCopySystemVersionDictionary',
                  164:'_lab_build_alloc',171:'_lab_version_lookup',172:'_lab_vhold',176:'_lab_build_init',
                  178:'_lab_vdrop20',180:'_lab_build_alloc',183:'_lab_send_previous',184:'_lab_vhold',
                  188:'_lab_build_init',190:'_lab_vdrop20',193:'_lab_send_restore',194:'_lab_vhold'})
    refs.update({47:('_lab_defaults_class',24,'locals'),162:('_lab_build_class',21,'builds'),
                 166:('_lab_build_key_cell',8,8)})
    parts['_lab_sb_prefix']=([*main,*b['main'][152:]],calls,refs)
    getter=frame('boot',36)
    if base: getter[11]=getter[19]=0xd503201f
    parts['_lab_boot_getter']=(getter,{32:'_objc_retainAutoreleaseReturnValue',
                                       40:'_lab_boot_once_f' if base else '_dispatch_once'},
        {7:('_lab_stack_class',16,16),13:('_lab_block_flags',9,'flags'),17:('_lab_make_boot',16,None),
         20:('_lab_descriptor',8,None),24:('_lab_boot_once',8,8),28:('_lab_boot_offset',8,'offset'),
         37:('_lab_boot_once',0,None)})
    parts['_lab_make_boot']=(frame('make',16),{7:'_lab_boot_alloc',20:'_lab_release_x1'},
        {5:('_lab_boot_class',8,0),9:('_lab_boot_offset',9,'offset')})
    # End the property list after two bindings. Restore the original 64-byte frame.
    bind=[*b['bind'],0xa9437bfd,0xa9424ff4,0xa94157f6,0x910103ff,0xd65f0fff]
    if base: bind[0],bind[-1]=0xd503201f,0xd65f03c0
    parts['_lab_bind_boot']=(bind,{11:'_lab_property',12:'_lab_vhold',20:'_lab_bind_key',21:'_lab_vdrop20',
                                  25:'_lab_property',26:'_lab_vhold',34:'_lab_bind_key',35:'_lab_vdrop20'},
        {7:('_lab_text_class',22,'strings'),9:('_lab_previous_prop',2,None),14:('_lab_previous_key',3,None),
         23:('_lab_restore_prop',2,None),28:('_lab_restore_key',3,None)})
    parts['__CFCopySystemVersionDictionary']=(frame('copy',17,12),{10:'_lab_version_retain',15:'_lab_version_slow'},
        {0:('_lab_version_token',8,8),4:('_lab_version_dict',8,0)})
    parts['_lab_version_slow']=(b['once'],{4:'_lab_version_once'},
        {0:('_lab_version_token',0,None),2:('_lab_version_block',1,None)})
    parts['_lab_version_make']=(frame('create',19),{9:'_lab_path_copy',11:'_lab_read_version',14:'_lab_path_drop'},
        {4:('_lab_allocator',8,None),7:('_lab_version_path',1,None),15:('_lab_version_dict',8,'store20')})
    def sends(table,claims,drops):
        d={i:'_lab_v'+name.split(':')[0] for i,name in table.items()}
        d.update({i:'_lab_vhold' for i in claims})
        d.update({i:'_lab_vdrop'+str(reg) for i,reg in drops.items()})
        return d
    init=sends(INIT,[23,47,56,66,70,91,101,119],{30:23,43:8,51:23,61:8,62:21,77:25,96:8,97:22,
                                                  115:8,126:22,128:21,129:19})
    init.update({9:'_lab_vhold2',17:'_lab_build_super'})
    parts['_lab_build_init']=(frame('init',137),init,
        {11:('_lab_build_class',8,8),14:('_lab_init_name',8,'add1'),20:('_lab_charset_class',24,'charsets'),
         110:('_lab_empty_string',0,None)})
    for i,name in enumerate(ACCESS):
        parts['_lab_v'+name]=(b['access'][i*2:i*2+2],{},{})
    parts['_lab_build_destroy']=(frame('destroy',15),{i:'_lab_vclear' for i in (7,10,19)},{})
    compare=sends(COMPARE,[26,30,52,58,64,68],{36:24,37:23,60:21,74:21,75:20,78:19})
    compare.update({9:'_lab_vhold2',54:'_lab_vdrop'})
    # The nil argument error handler is outside this slice. Trap on that branch.
    parts['_lab_build_compare']=([*frame('compare',84),0xd4200000],compare,{})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(report):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in report['version'].values())
    return ('#define LAB_VERSION 1\nstatic const uint64_t version_ranges[][3]={\n'+rows+'};\n'
            'static const char version_plist[]='+json.dumps(report['version_plist'])+';\n')


def lines(snapshots=False):
    reads=7 if snapshots else 4
    return [f'LIBKERNEL SB version SBBootDefaults slot 56, 2 bindings, {reads} build reads, {reads} restore reads',
            'LIBKERNEL SB version iPhone OS 27.0.1 build 24A446, 1 plist load, 4 copies',
            'LIBKERNEL SB version SBFBuildVersion 8 startup parses, 9 comparisons, 8 destroyed']


def continuation(c,entry,result):
    need(result.pop('next_sends')==['localDefaults','bootDefaults'],'Boot continuation')
    result['user_manager'].update(single_stop=196,multi_stop=196)
    result['boot_defaults']=dict(executed=True,slot=56,keys=['SBLastSystemVersion','SBLastRestoreIdentifier'],
                                 provider='controlled saved values')
    result['system_version']=dict(executed=True,source=PATH,build='24A446',version='27.0.1')
    pc=entry+201*4
    name='_NSSearchPathForDirectoriesInDomains'
    image='/System/Library/Frameworks/Foundation.framework/Foundation'
    need(resolve(c,pc,audit.u32(c.read(pc,4),0))==export(c,image,name),'Next path lookup')
    need(struct.unpack('<3I',c.read(pc-12,12))==(0x528000a0,0x52800021,0x52800022),'Path arguments')
    def pair(a):
        x,y=struct.unpack('<II',c.read(a,8))
        return page(a,x)+(y>>10&4095)
    def ptr(a): return c.maps[0][0]+(struct.unpack('<Q',c.read(a,8))[0]&0x3ffffffff)
    array=pair(entry+210*4)
    need(struct.unpack('<Q',c.read(array+8,8))[0]==2,'Path components')
    suffix=[audit.string(c.read(ptr(ptr(ptr(array+16)+8*i)+16),96),0) for i in range(2)]
    need(suffix==['SpringBoard','SBLastRestoreIdentifier'],'Restore path')
    next_sends=[]
    for i,sel in [(204,'firstObject'),(207,'pathComponents'),(212,'arrayByAddingObjectsFromArray:'),
                  (217,'pathWithComponents:'),(230,'stringWithContentsOfFile:encoding:error:')]:
        site=entry+i*4
        stub=branch(site,audit.u32(c.read(site,4),0))
        need(audit.string(c.read(pair(stub),96),0)==sel,'Restore path selector '+sel)
        next_sends.append(sel)
    result['next_call']=dict(symbol=name,image=image,arguments=[5,1,1],executed=False)
    result['restore_path']=dict(components=suffix,selectors=next_sends,executed=False)



def verify_inputs(lab,report):
    """Flip bytes only in the host reader, leaving the cache untouched."""
    from unittest.mock import patch
    xml=report['version_plist'].encode('ascii')
    for altered in (xml.replace(b'24A446',b'24A447'),xml[:-1],b''):
        with patch.object(subprocess,'check_output',return_value=altered):
            try: system_plist(lab)
            except ValueError as exc:
                need(str(exc)=='Unexpected SystemVersion.plist','Unexpected plist control failure')
            else: raise AssertionError('Accepted changed SystemVersion.plist')
    print('PASS modified, truncated and empty SystemVersion.plist rejected')
    read=audit.Cache.read
    for key,(address,size,_) in report['version'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Version source '+key,'Unexpected version control failure '+str(exc))
            else: raise AssertionError('Accepted changed version input '+key)
    print('PASS',len(report['version']),'altered version input ranges rejected')
