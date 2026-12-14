"""Resolve the startup signpost and UserManagement chain from build 24A446."""
import hashlib,json,struct
from inventory import audit
from frameworks import need
from method_index import method_lists,method_entries
from entry_model import branch,page,resolve,export,OBJC,TRACE

UM='/System/Library/PrivateFrameworks/UserManagement.framework/UserManagement'
KERNEL='/usr/lib/system/libsystem_kernel.dylib'
EVENT='SB_STARTUP'
FORMAT=' enableTelemetry=YES '
FIELDS=['MKBDeviceModeKey','MKBDeviceModeMultiUser','MKBUserTypeKey','MKBUserTypeEphimeral']
PINS={
    'main':(105,'7ad6394100bb22b96679d9a797000fdb1e4301299899dcf76119168966ae4c47'),
    'shared':(40,'aa9ba1988abab981b20c13335a3b7fae7e357490733ab948ab830059ad7df4ca'),
    'make':(14,'8b834f14995b122143c0d2a430638955d07bbf040928cc426eaaca8478d43d62'),
    'init':(16,'38776cadc7eef248cab7880bcba032ed9cf96cb438540e0763140629e62dca32'),
    'multi':(3,'1685899bb25cc2eae11a0d5d6a23fbd40c7ae38a35f4c267f390296a7ab86a2f'),
    'read':(8,'0fe00cc96207a1ce9d74c148d49ccb243737ded067c49bac875ca8c3c4b999d3'),
    'mode':(60,'91c75cbc76d2dff185d4d3b8694f938ce1398efac9f68714384373d9b70830fc'),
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
    def ro(cls): return ptr(cls+32)&~7
    with c.base.open('rb') as f:
        f.seek(464)
        strings=low+q(low+struct.unpack('<Q',f.read(8))[0]+48)
    def method(cls,name,abi):
        matches=[]
        for _,table in method_lists(c,ptr(ro(cls)+32),len(c.images)):
            for i,(sel,typ,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(c,table))):
                if string(strings+sel)==name:
                    need(string(strings+typ)==abi,'Method ABI '+name)
                    matches.append(table+16+12*i+delta)
        need(len(matches)==1,'Method resolution '+name)
        return matches[0]
    ranges,bodies={},{}
    def source(key,a):
        n,digest=PINS[key]
        data=c.read(a,n*4)
        need(hashlib.sha256(data).hexdigest()==digest,'UserManagement bytes '+key)
        ranges[key]=[a,len(data),audit.mix(audit.SEED,data)]
        bodies[key]=struct.unpack('<%dI'%n,data)
        return a
    def selector(pc,name):
        stub=branch(pc,u(pc))
        need(u(pc)>>26==37 and u(stub)&0x9f00001f==0x90000001 and
             u(stub+4)&0xffc003ff==0x91000021 and u(stub+8)>>26==5 and
             string(pair(stub))==name,'Unexpected selector '+name)
    def call(pc,lib,name):
        need(resolve(c,pc,u(pc))==export(c,lib,name),'UserManagement call '+name)

    main=source('main',report['sb_entry']['entry'])
    sb=report['roots'][0]
    need(pair(main+69*4)==c.images[sb] and string(pair(main+71*4))==EVENT and
         string(pair(main+73*4))==FORMAT,'Second signpost')
    for i,lib,name in [(63,sb,'_SBLogTelemetrySignposts'),(64,OBJC,'_objc_claimAutoreleasedReturnValue'),
                       (66,TRACE,'_os_signpost_enabled'),(80,TRACE,'__os_signpost_emit_with_name_impl'),
                       (81,OBJC,'_objc_release_x19'),(88,KERNEL,'_kdebug_trace'),
                       (92,OBJC,'_objc_claimAutoreleasedReturnValue'),(96,OBJC,'_objc_release_x19'),
                       (104,KERNEL,'_kdebug_trace')]:
        call(main+i*4,lib,name)
    selector(main+91*4,'sharedManager')
    selector(main+94*4,'isMultiUser')
    need(u(main+97*4)==0x34000234,'Single-user branch to instruction 114')
    manager=ptr(pair(main+89*4,8))
    need(manager==export(c,UM,'_OBJC_CLASS_$_UMUserManager') and u(ro(manager)+8)==40 and
         ptr(manager+8)==export(c,OBJC,'_OBJC_CLASS_$_NSObject'),'Manager layout')
    shared=source('shared',method(ptr(manager),'sharedManager','@16@0:8'))
    make=source('make',pair(shared+15*4))
    init=source('init',method(manager,'init','@16@0:8'))
    need(pair(shared+22*4,8)==pair(shared+35*4) and pair(shared+26*4,8)==pair(make+20,8) and
         q(pair(shared+44,8))==0xc0000000 and q(pair(shared+72)+8)==40,'Manager block')
    stub=branch(shared+152,u(shared+152))
    need(ptr(pair(stub))==export(c,'/usr/lib/system/libdispatch.dylib','_dispatch_once'),'Manager once')
    call(shared+136,OBJC,'_objc_retainAutoreleaseReturnValue')
    call(make+16,OBJC,'_objc_opt_new')
    call(make+52,OBJC,'_objc_release_x1')
    need(ptr(pair(init+16,8))==manager and string(pair(init+28))=='init','Manager super init')
    call(init+40,'/usr/lib/objc/libobjcMsgSend.dylib','_objc_msgSendSuper2')
    multi=source('multi',method(manager,'isMultiUser','B16@0:8'))
    kb=ptr(pair(multi,8))
    need(kb==export(c,UM,'_OBJC_CLASS_$_UMMobileKeyBag'),'Mode source')
    read=source('read',branch(multi+8,u(multi+8)))
    call(read+12,OBJC,'_objc_opt_self')
    mode=source('mode',method(ptr(kb),'initialize','v16@0:8'))
    call(mode+76,UM,'_UMUserTypeDeviceMode')
    need(pair(read+16)==pair(mode+124),'Mode byte mismatch')
    for i in (24,38): selector(mode+4*i,'objectForKeyedSubscript:')
    for i in (30,44): selector(mode+4*i,'isEqualToString:')
    for i in (25,39): call(mode+4*i,OBJC,'_objc_claimAutoreleasedReturnValue')
    for i,reg in [(49,20),(50,19),(59,0)]: call(mode+4*i,OBJC,'_objc_release_x'+str(reg))
    fields=[ptr(ptr(pair(mode+4*i))+16) for i in (20,27,34,41)]
    need([string(a) for a in fields]==FIELDS,'Mode dictionary constants')
    return dict(ranges=ranges,fields=fields),bodies


def extend(lab,report,arch,parts):
    meta,b=inspect(lab,report)
    need(meta==report['users'],'Changed UserManagement inputs')
    main,calls,refs=parts['_lab_sb_prefix']
    need(b['main'][:63]==main,'UserManagement boundary')
    calls.update({63:'_lab_sb_log',64:'_objc_claimAutoreleasedReturnValue',66:'_lab_startup_enabled',
                  80:'_lab_startup_emit',81:'_objc_release_x19',88:'_lab_startup_trace',
                  91:'_lab_send_shared',92:'_objc_claimAutoreleasedReturnValue',
                  94:'_lab_send_multi',96:'_objc_release_x19',104:'_lab_multi_trace'})
    refs.update({69:('_lab_image_header',0,None),71:('_lab_startup_name',4,None),
                 73:('_lab_startup_format',5,None),89:('_lab_manager_class',8,0)})
    parts['_lab_sb_prefix']=(b['main'],calls,refs)
    if arch=='experimental':
        parts['_lab_shared_getter']=(b['shared'],{34:'_objc_retainAutoreleaseReturnValue',38:'_dispatch_once'},
            {5:('_lab_stack_class',16,16),11:('_lab_block_flags',9,'flags'),
             15:('_lab_make_manager',16,None),18:('_lab_descriptor',8,None),
             22:('_lab_manager_once',8,8),26:('_lab_manager',8,0),35:('_lab_manager_once',0,None)})
    parts['_lab_make_manager']=(b['make'],{4:'_objc_opt_new',13:'_lab_release_x1'},
                                {5:('_lab_manager',8,'replace')})
    def frame(key):
        w=list(b[key])
        if arch=='baseline':
            need((w[0],w[-1])==(0xd503237f,0xd65f0fff),'Manager frame')
            w[0],w[-1]=0xd503201f,0xd65f03c0
        return w
    parts['_lab_manager_init']=(frame('init'),{10:'_lab_manager_super'},
                                {4:('_lab_manager_class',8,8),7:('_lab_init_name',1,None)})
    parts['_lab_is_multi']=(b['multi'],{2:'_lab_read_multi'},{0:('_lab_mode_class',8,0)})
    parts['_lab_read_multi']=(frame('read'),{3:'_lab_load_mode'},{4:('_lab_multi',8,'read_byte')})
    # Retain the frame and device-mode logic. Omit notification registration
    # (5..16). All internal branches in the retained body stay within it.
    code=b['mode'][:5]+b['mode'][17:]
    actions={19:'_lab_mode_source',24:'_lab_mode_lookup',25:'_lab_mode_claim',30:'_lab_mode_equal',
             38:'_lab_mode_lookup',39:'_lab_mode_claim',44:'_lab_mode_equal',49:'_lab_mode_release20',
             50:'_lab_mode_release19',59:'_lab_mode_release'}
    data={20:('_lab_mode_key',8,None),27:('_lab_multi_value',8,None),31:('_lab_multi',8,'write_byte'),
          34:('_lab_type_key',8,None),41:('_lab_ephemeral_value',8,None),46:('_lab_ephemeral',8,'mark_byte')}
    parts['_lab_mode_init']=(code,{i-12:v for i,v in actions.items()},{i-12:v for i,v in data.items()})
    # Invalid arguments in the priority helper fall through to its error shim.
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(info):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in info['ranges'].values())
    fields=','.join(str(a)+'ULL' for a in info['fields'])
    return ('#define LAB_USERS 1\nstatic const uint64_t user_ranges[][3]={\n'+rows+
            '};\nstatic const uint64_t user_fields[]={'+fields+'};\n')


def lines(wallpaper=False):
    return ['LIBKERNEL SB users SB_STARTUP 1 event, 4 traces, 2 multi-user traces',
            f'LIBKERNEL SB users sharedManager {7 if wallpaper else 4}, init 1, isMultiUser {11 if wallpaper else 8}, singleton released',
            'LIBKERNEL SB users missing 0 single 0 multi 1 ephemeral 1, 4 fixture reads',
            'LIBKERNEL SB users single branch 2 multi branch 2, 6 dictionary lookups']
