"""Read-only resolution of the three defaults sends in the pinned 24A446 cache."""
import hashlib,json,struct
from inventory import audit
from frameworks import need
from method_index import method_entries,method_lists
from entry_model import page,branch,resolve,export,OBJC,CALLS,DATA

SBF='/System/Library/PrivateFrameworks/SpringBoardFoundation.framework/SpringBoardFoundation'
CF='/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'
PINS={
    'main':(61,'ab779d5518dbf15ceb4c8f29fefc1779d944ec1916d05629ef95d2df93eb83cd'),
    'local':(17,'e26de77013f3603a70625a05f04dbf01dcd9d357420dfccb6c83d3b1ceed5d7a'),
    'create_local':(15,'11e9f8654c1fce76945568036d8a35f48b2548e38b824e7aa93848301366eec1'),
    'misc':(42,'6ef1937f3e438c00eb0e03ac95b61a0fb01e96b9988a095a354ed3a54816a41a'),
    'create_misc':(21,'76e76e7ca427031741339b5157af7f2fe09e2e5ce0ecb3db285eb3e9c216ef65'),
    'bind':(172,'f0f7be2acb276fc4b3cf4396db529dcbbd1a1c8f3f0d9a0ab17fbf22ab1601a8'),
}


def inspect(lab,report):
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    low=cache.maps[0][0]
    def word(addr):
        return audit.u32(cache.read(addr,4),0)
    def ptr(addr):
        raw=struct.unpack('<Q',cache.read(addr,8))[0]
        need(raw,'Null cache reference')
        return low+(raw&0x3ffffffff)
    def string(addr):
        return audit.string(cache.read(addr,256),0)
    def pair(pc,scale=1):
        return page(pc,word(pc))+(word(pc+4)>>10&4095)*scale
    def cfstring(pc):
        return ptr(pair(pc)+16)
    def ro(cls):
        return ptr(cls+32)&~7
    with cache.base.open('rb') as f:
        f.seek(464)
        opt=low+struct.unpack('<Q',f.read(8))[0]
    strings=low+struct.unpack('<Q',cache.read(opt+48,8))[0]
    def method(cls,selector,abi):
        matches=[]
        for _,table in method_lists(cache,ptr(ro(cls)+32),len(cache.images)):
            for i,(name,typ,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(cache,table))):
                if string(strings+name)==selector:
                    need(string(strings+typ)==abi,'Unexpected method ABI '+selector)
                    matches.append(table+16+i*12+delta)
        need(len(matches)==1,'Missing or ambiguous method '+selector)
        return matches[0]
    def field(cls,offset,size,label):
        table=ptr(ro(cls)+offset)
        n=word(table+4)
        need(word(table)==size and 0<n<=256,'Property or ivar list')
        rows=[table+8+i*size for i in range(n)]
        found=[r for r in rows if string(ptr(r+(8 if size==32 else 0)))==label]
        need(len(found)==1,'Missing or ambiguous field '+label)
        return found[0]
    def source(key,address):
        n,sha=PINS[key]
        data=cache.read(address,n*4)
        need(hashlib.sha256(data).hexdigest()==sha,'Changed defaults source '+key)
        bodies[key]=struct.unpack('<%dI'%n,data)
        ranges[key]=[address,len(data),audit.mix(audit.SEED,data)]

    bodies,ranges={},{}
    main=report['sb_entry']['entry']
    source('main',main)
    sbclass=ptr(pair(main+47*4,8))
    need(sbclass==export(cache,report['roots'][0],'_OBJC_CLASS_$_SBDefaults'),'First class')
    local=method(ptr(sbclass),'localDefaults','@16@0:8')
    source('local',local)
    once=branch(local+52,word(local+52))
    create=ptr(pair(once+8)+16)
    source('create_local',create)
    lc=ptr(pair(create+12,8))
    need(lc==export(cache,SBF,'_OBJC_CLASS_$_SBLocalDefaults') and word(ro(lc)+8)==376,'Local provider')
    misc=method(lc,'miscellaneousDefaults','@16@0:8')
    source('misc',misc)
    capture=pair(misc+17*4)
    source('create_misc',capture)
    mc=ptr(pair(capture+20,8))
    need(mc==export(cache,SBF,'_OBJC_CLASS_$_SBMiscellaneousDefaults') and word(ro(mc)+8)==48,
         'Miscellaneous provider')
    for pc in (create+20,capture+28):
        need(resolve(cache,pc,word(pc))==export(cache,OBJC,'_objc_alloc_init'),'Provider allocation')
    for pc in (create+56,capture+80):
        need(resolve(cache,pc,word(pc))==export(cache,OBJC,'_objc_release_x1'),'Replacement release')
    need(resolve(cache,misc+128,word(misc+128))==export(cache,OBJC,'_objc_retainAutoreleaseReturnValue'),
         'Miscellaneous return')
    need(ptr(pair(branch(misc+160,word(misc+160))))==export(cache,'/usr/lib/system/libdispatch.dylib','_dispatch_once'),
         'Unexpected once binding')
    for i,name in [(50,'_objc_claimAutoreleasedReturnValue'),(53,'_objc_claimAutoreleasedReturnValue'),
                   (57,'_objc_release_x20'),(58,'_objc_release_x19'),(60,'_xpc_transactions_enable')]:
        lib=OBJC if i!=60 else '/usr/lib/system/libxpc.dylib'
        need(resolve(cache,main+i*4,word(main+i*4))==export(cache,lib,name),'Unexpected caller '+name)
    slot=field(lc,48,32,'_lazy_miscellaneousDefaults')
    offset=ptr(slot)
    need(word(offset)==176 and word(slot+28)==8 and string(ptr(slot+16))=='@"SBMiscellaneousDefaults"' and
         offset==pair(misc+112,4)==pair(capture+36,4),'Lazy slot mismatch')
    prop=field(mc,64,16,'enableDynamicJetsamLimits')
    attr=ptr(prop+8)
    need(string(attr)=='TB,R,D,N','Expected a read-only dynamic Boolean')
    parent=ptr(mc+8)
    need(string(ptr(ro(parent)+24))=='SBAbstractSpringBoardDefaultDomain','Unexpected domain superclass')
    init=method(parent,'init','@16@0:8')
    domain=cfstring(init)
    bind=method(mc,'_bindAndRegisterDefaults','v16@0:8')
    source('bind',bind)
    # Verify the selector stub destinations as well as the pinned call sites.
    for index,expected in [(161,'stringWithUTF8String:'),
                           (170,'_bindProperty:withDefaultKey:toDefaultValue:options:')]:
        pc=bind+4*index
        stub=branch(pc,word(pc))
        need(word(pc)>>26==37 and word(stub)&0x9f00001f==0x90000001 and
             word(stub+4)&0xffc003ff==0x91000021 and word(stub+8)>>26==5 and
             string(pair(stub))==expected,'Unexpected defaults registration selector')
    name=pair(bind+159*4)
    key=cfstring(bind+164*4)
    boolean=pair(bind+94*4,8)
    need(string(domain)=='com.apple.springboard' and string(name)==string(ptr(prop)) and
         string(key)=='SBEnableDynamicJetsamLimits','Unexpected preference registration')
    truth=export(cache,CF,'___kCFBooleanTrue')
    need(ptr(boolean)==truth,'Unexpected registered Boolean')
    flags=struct.unpack('<Q',cache.read(pair(misc+52,8),8))[0]
    descriptor=struct.unpack('<QQ',cache.read(pair(misc+80),16))
    need(flags==0xc0000000 and descriptor[1]==40,'Stack block layout')
    info=dict(ranges=ranges,domain=domain,key=key,name=name,attr=attr,offset=offset,
              boolean=boolean,truth=truth,flags=flags,descriptor=list(descriptor))
    return info,bodies


def header(meta):
    lines=['#define LAB_DEFAULTS 1']
    for k in ('domain','key','name','attr','offset','boolean','truth'):
        lines.append(f'#define PREF_{k.upper()} {meta[k]}ULL')
    lines.append('static const uint64_t defaults_ranges[][3]={')
    for addr,n,h in meta['ranges'].values():
        lines.append(f'    {{{addr}ULL,{n},{h}ULL}},')
    return '\n'.join(lines)+'\n};\n'


def lines(count=61,preferences=False,alerts=False):
    return [f'LIBKERNEL SB defaults {count} instructions, 4 runs, logging enabled 1 disabled 3',
            f'LIBKERNEL SB defaults localDefaults {23 if alerts else 19 if preferences else 11 if count>=431 else 8 if count>=196 else 4} miscellaneousDefaults {8 if alerts else 4} enableDynamicJetsamLimits 4',
            'LIBKERNEL SB defaults com.apple.springboard SBEnableDynamicJetsamLimits registered 1 false 0 true 1 removed 1',
            'LIBKERNEL SB defaults 2 lazy providers, slot 176, 3 transaction requests observed locally',
            f'LIBKERNEL SB defaults {62 if alerts else 54 if preferences else 34 if count>=1007 else 31 if count>=431 else 28 if count>=196 else 20 if count>=105 else 12} claims, 4 pools drained, both providers released']


def plan(lab,report,arch):
    if 'defaults' not in report: return None
    meta,b=inspect(lab,report)
    need(meta==report['defaults'],'Changed defaults inputs')
    calls={**CALLS,49:'_lab_send_local',50:'_objc_claimAutoreleasedReturnValue',
           52:'_lab_send_misc',53:'_objc_claimAutoreleasedReturnValue',55:'_lab_send_limits',
           57:'_objc_release_x20',58:'_objc_release_x19',60:'_lab_transaction_request'}
    parts={
        '_lab_sb_prefix':(b['main'],calls,{**DATA,47:('_lab_defaults_class',24,0)}),
        '_lab_local_defaults':(b['local'],{9:'_objc_retainAutoreleaseReturnValue',13:'_lab_init_local'},
                               {0:('_lab_local_once',8,8),4:('_lab_local_object',8,0)}),
        '_lab_make_local':(b['create_local'],{5:'_objc_alloc_init',14:'_lab_release_x1'},
                           {3:('_lab_local_class',8,0),6:('_lab_local_object',8,'replace')}),
        '_lab_make_misc':(b['create_misc'],{7:'_objc_alloc_init',20:'_lab_release_x1'},
                          {5:('_lab_misc_class',8,0),9:('_lab_misc_offset',9,'offset')})}
    if arch=='experimental':
        parts['_lab_misc_getter']=(b['misc'],{32:'_objc_retainAutoreleaseReturnValue',40:'_dispatch_once'},
            {7:('_lab_stack_class',16,16),13:('_lab_block_flags',9,'flags'),
             17:('_lab_make_misc',16,None),20:('_lab_descriptor',8,None),
             24:('_lab_misc_once',8,8),28:('_lab_misc_offset',8,'offset'),37:('_lab_misc_once',0,None)})
    if 'priority' in report:
        from priority_model import extend
        extend(lab,report,arch,parts)
    if 'users' in report:
        from user_model import extend
        extend(lab,report,arch,parts)
    if 'io' in report:
        from io_model import extend
        extend(lab,report,arch,parts)
    if 'sqlite' in report:
        from sqlite_model import extend
        extend(lab,report,arch,parts)
    if 'language' in report:
        from language_model import extend
        extend(lab,report,arch,parts)
    if 'version' in report:
        from version_model import extend
        extend(lab,report,arch,parts)
    if 'paths' in report:
        from path_model import extend
        extend(lab,report,arch,parts)
    if 'restore' in report:
        from restore_model import extend
        extend(lab,report,arch,parts)
    if 'migration' in report:
        from migration_model import extend
        extend(lab,report,arch,parts)
    if 'wallpaper' in report:
        from wallpaper_model import extend
        extend(lab,report,arch,parts)
    if 'snapshots' in report:
        from snapshot_model import extend
        extend(lab,report,arch,parts)
    if 'chrono' in report:
        from chrono_model import extend
        extend(lab,report,arch,parts)
    if 'uikit' in report:
        from uikit_model import extend
        extend(lab,report,arch,parts)
    if 'events' in report:
        from event_model import extend
        extend(lab,report,arch,parts)
    if 'workspace' in report:
        from workspace_model import extend
        extend(lab,report,arch,parts)
    if 'composition' in report:
        from composition_model import extend
        extend(lab,report,arch,parts)
    if 'controller' in report:
        from controller_model import extend
        extend(lab,report,arch,parts)
    if 'splash' in report:
        from splash_model import extend
        extend(lab,report,arch,parts)
    if 'buttons' in report:
        from buttons_model import extend
        extend(lab,report,arch,parts)
    if 'restart' in report:
        from restart_model import extend
        extend(lab,report,arch,parts)
    if 'appearance' in report:
        from appearance_model import extend
        extend(lab,report,arch,parts)
    if 'preferences' in report:
        from preferences_model import extend
        extend(lab,report,arch,parts)
    if 'policy' in report:
        from policy_model import extend
        extend(lab,report,arch,parts)
    if 'alerts' in report:
        from alerts_model import extend
        extend(lab,report,arch,parts)
    if 'notification_center' in report:
        from notification_model import extend
        extend(lab,report,arch,parts)
    return parts
