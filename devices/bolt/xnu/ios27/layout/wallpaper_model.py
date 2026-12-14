"""Relocate the iOS 24A446 session check, wallpaper purge and legacy file migration."""
import hashlib, json, struct
from inventory import audit
from frameworks import need
from entry_model import branch, page, resolve, export
from method_index import method_lists, method_entries
from path_model import FOUNDATION, SEARCH
import restore_model

NAMES=('LockBackground.jpg','HomeBackground.jpg','LockBackgroundPortrait.jpg',
       'HomeBackgroundLandscape.jpg','LockBackgroundThumbnail.jpg','HomeBackgroundThumbnail.jpg')
PINS={
    'main':(1007,'dd3a9c44132f26bb2873ec6aef0684bf44a292b20e17193e513f6c2d3d9f41af'),
    'login':(3,'1ec9f93d76c0553429d5e4120cd4cac5b12104b0bc30857eb3adca00334bf8c6'),
    'wall':(65,'e47370aff3c1bbfc760987e1b06856910257e2773f9c6afb33f0b590dd96a6db'),
    'once':(5,'abaf8a784d363f07434c40fa5f89f454ff1e02f6be7651fd034e2067e276c5e1'),
    'purge':(150,'530903de981d1fe21b55af2c277a11a79de4405c676af0bb88ea67c92f1558b0'),
    'pt':(40,'c9a519896839986754239a0786668bf41b816c9a9603959fa3d7d18750ee7b7d'),
    'move':(32,'bd162365d97557839d05d42f6766fddbc9827d360d701ee99926cbf3c6b81dba'),
}


def inspect(lab,report):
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
             u(stub+8)>>26==5 and string(pair(stub))==name,'Wallpaper selector '+name)
    with c.base.open('rb') as f:
        f.seek(464)
        strings=low+q(low+struct.unpack('<Q',f.read(8))[0]+48)
    def ro(cls): return ptr(cls+32)&~7
    def method(cls,name):
        found=[t+16+i*12+delta for _,t in method_lists(c,ptr(ro(cls)+32),len(c.images))
               if u(t)==0xe000000f
               for i,(s,_,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(c,t)))
               if string(strings+s)==name]
        need(len(found)==1,'Method '+name)
        return found[0]
    def named(pc,name):
        cls=ptr(pair(pc,8))
        need(string(ptr(ro(cls)+24))==name,'Wallpaper class '+name)
        return cls
    ranges,b={},{}
    def code(key,addr):
        count,digest=PINS[key]
        raw=c.read(addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,'Wallpaper source '+key)
        ranges[key]=[addr,len(raw),audit.mix(audit.SEED,raw)]
        b[key]=struct.unpack('<%dI'%count,raw)
        return addr
    main=code('main',report['sb_entry']['entry'])
    um=named(main+89*4,'UMUserManager')
    need(ptr(page(main+431*4,u(main+431*4))+4064)==um,'Session manager receiver')
    login=code('login',method(um,'isLoginSession'))
    named(login,'UMMobileKeyBag')
    cls=named(main+810*4,'PBUIWallpaperCache')
    getter=code('wall',method(ptr(cls),'wallpaperCache'))
    once=code('once',target(getter+52))
    need(u(ro(cls)+8)==40 and pair(once)==pair(getter,8) and
         ptr(pair(once+8)+16)==getter+68 and pair(getter+16,8)==pair(getter+204,8),'Cache once')
    purge=code('purge',method(cls,'removeEverythingWithCompletion:'))
    for i,j,size in [(31,111,40),(55,117,40),(82,119,48)]:
        desc={31:34,55:58,82:80}[i]
        need(pair(purge+i*4)==purge+j*4 and q(pair(purge+desc*4)+8)==size,'Purge capture')
    need(q(pair(purge+108,8))==0xc0000000,'Purge flags')
    for i,s in [(24,'sharedConnection'),(27,'isEphemeralMultiUser'),
                (33,'pathProviderForSystemContainerForCurrentProcess'),(36,'pathProviderForCurrentContainer'),
                (43,'optionsWithContainerPathProvider:'),(50,'initWithOptions:')]:
        selector(getter+i*4,s)
    mkdir='createDirectoryAtPath:withIntermediateDirectories:attributes:error:'
    for i,s in [(66,'removeAllImagesWithCompletion:'),(127,'defaultManager'),
                (132,'removeItemAtPath:error:'),(138,mkdir)]:
        selector(purge+i*4,s)
    pt=code('pt',method(ptr(named(main+905*4,'PTDefaults')),'sharedInstance'))
    need(ptr(pair(pt+76)+16)==pt+88 and pair(pt+68)==pair(pt,8),'Prototype once')
    selector(pt+120,'_initWithDomain:')
    # Follow both levels of the cache stubs before binding the guest calls.
    for i,s in [(10,'group_create'),(12,'group_enter'),(14,'group_enter'),(17,'get_global_queue'),
                (43,'group_notify'),(93,'async'),(118,'group_leave'),(140,'group_leave'),
                (None,'once')]:
        for a in ([purge+i*4] if i is not None else [once+16,pt+84]):
            need(ptr(pair(resolve(c,a,u(a))))==export(c,'/usr/lib/system/libdispatch.dylib','_dispatch_'+s),
                 'Wallpaper dispatch '+s)
    fm=named(main+291*4,'NSFileManager')
    move=code('move',method(fm,'moveItemAtPath:toPath:error:'))
    selector(move+124,'moveItemAtPath:toPath:options:error:')
    for i,name in [(802,'sharedManager'),(805,'isMultiUser'),(808,'isLoginSession'),(812,'wallpaperCache'),
                   (816,'removeEverythingWithCompletion:'),(836,'initWithObjects:'),(845,'objectAtIndex:'),
                   (861,mkdir),(868,'contentsOfDirectoryAtPath:error:'),(890,'containsObject:'),
                   (911,'setShouldClearPrototypeCachesForMigration:'),(918,'setActivePrototypingEnabled:'),
                   (925,'setPrototypeSettingsEnabled:'),(930,'compareBuildVersion:withPrecision:'),
                   (943,'setShouldClearSettingsArchivesForMigration:'),(978,'removeItemAtPath:error:'),
                   (988,'moveItemAtPath:toPath:error:')]:
        selector(main+i*4,name)
    for i in [852,971,981]: selector(main+4*i,'stringByAppendingPathComponent:')
    for i in [907,914,921,939]: selector(main+4*i,'sharedInstance')
    for i in [874,899,955,998]: selector(main+4*i,'countByEnumeratingWithState:objects:count:')
    need(resolve(c,main+841*4,u(main+841*4))==export(c,FOUNDATION,SEARCH),'Wallpaper Library search')
    for pc,s in zip([main+4*i for i in (834,831,829,826,824,821,849)]+[pt+112],
                    (*NAMES,'SpringBoard','com.apple.PrototypeTools')):
        literal=pair(pc)
        need(q(literal+24)==len(s) and string(ptr(literal+16))==s,'Wallpaper literal '+s)
    return ranges,b


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['wallpaper'],'Changed wallpaper inputs')
    base=arch=='baseline'
    trap,nop=0xd4200000,0xd503201f
    def frame(key,start,end,ret):
        w=list(b[key][start:end])
        if base:
            need(w[0]==0xd503237f and w[ret] in (0xd50323ff,0xd65f0fff),'Wallpaper frame '+key)
            w[0]=nop
            w[ret]=0xd65f03c0 if w[ret]==0xd65f0fff else nop
        return w
    prior,calls,refs=parts['_lab_sb_prefix']
    need(len(prior)==804 and calls.pop(803)=='_lab_same_boot','Wallpaper boundary')
    w=[*prior[:801],*b['main'][801:],0x14000003,prior[802],prior[803]]
    w[280]=0x14000000|(1008-280)
    # The two previous branch observers occupied the page loads for this receiver.
    w[801]=0x94000000
    w[886]=w[966]=trap
    calls.update({801:'_lab_wall_receiver',802:'_lab_send_shared',803:'_objc_claimAutoreleasedReturnValue',
        805:'_lab_send_multi',808:'_lab_login',812:'_lab_wall_get',813:'_lab_wall_hold',
        816:'_lab_wall_clear',817:'_lab_wall_drop20',820:'_lab_names_alloc',836:'_lab_names_init',
        841:SEARCH,842:'_lab_phold',845:'_lab_path_index',846:'_lab_phold',848:'_lab_pdrop20',
        852:'_lab_wall_path',853:'_lab_phold',861:'_lab_fm_create',868:'_lab_fm_list',
        869:'_lab_wall_list_hold',874:'_lab_enumerate',890:'_lab_wall_contains',899:'_lab_enumerate',
        904:'_lab_wall_list_drop24',911:'_lab_clear_prototypes',918:'_lab_disable_active',
        925:'_lab_disable_settings',930:'_lab_wall_compare',943:'_lab_clear_archives',
        950:'_lab_wall_list_hold21',955:'_lab_enumerate',971:'_lab_wall_path',972:'_lab_phold',
        978:'_lab_fm_remove',981:'_lab_wall_path',982:'_lab_phold',988:'_lab_fm_move',
        989:'_lab_pdrop20',990:'_lab_pdrop26',998:'_lab_enumerate',1001:'_lab_wall_list_drop24',
        1009:'_lab_same_boot'})
    for i in (907,914,921,939):
        calls[i]='_lab_pt_get'
        calls[i+1]='_lab_pt_hold'
        calls[i+5]='_lab_pt_drop20'
    refs.update({810:('_lab_wall_class',8,0),818:('_lab_array_class',8,0),
                 849:('_lab_sb_folder',2,None),905:('_lab_pt_class',24,'pt_receivers')})
    for n,(i,reg) in enumerate([(834,2),(831,9),(829,8),(826,9),(824,8),(821,8)]):
        refs[i]=(f'_lab_wall_name{n}',reg,None)
    parts['_lab_sb_prefix']=(w,calls,refs)
    parts['_lab_login']=(b['login'],{2:'_lab_login_fixture'},{0:('_lab_mode_class',8,0)})
    for kind in ('wall','pt'):
        getter=list(b[kind][:17])
        if base: getter[10]=getter[15]=nop
        parts['_lab_'+kind+'_get']=(getter,{9:'_lab_identity',13:'_lab_'+kind+'_once'},
            {0:('_lab_'+kind+'_token',8,8),4:('_lab_'+kind+'_value',8,0)})
        stub=b['once'] if kind=='wall' else b['pt'][17:22]
        parts['_lab_'+kind+'_once']=(stub,{4:'_lab_once_'+kind},
            {0:('_lab_'+kind+'_token',0,None),2:('_lab_'+kind+'_block',1,None)})
    parts['_lab_pt_make']=(frame('pt',22,40,13),
        {5:'_lab_pt_alloc',8:'_lab_pt_init',17:'_lab_release_previous'},
        {3:('_lab_pt_class',8,0),6:('_lab_pt_name',2,None),9:('_lab_pt_value',8,'replace')})
    parts['_lab_wall_make']=(frame('wall',17,65,43),
        {7:'_lab_profile_connection',8:'_lab_identity',10:'_lab_profile_ephemeral',12:'_lab_profile_drop19',
         16:'_lab_system_factory',17:'_lab_wall_provider_hold',19:'_lab_current_factory',
         20:'_lab_wall_provider_hold',26:'_lab_wall_options',27:'_lab_identity',
         31:'_lab_wall_alloc',33:'_lab_wall_init',37:'_lab_previous_drop9',
         38:'_lab_wall_options_drop19',47:'_lab_wall_provider_drop'},
        {5:('_lab_profile_class',8,0),13:('_lab_factory_class',8,0),22:('_lab_options_class',8,0),
         29:('_lab_wall_class',8,0),34:('_lab_wall_value',8,'replace9')})
    clear=frame('purge',0,111,110)
    if base:
        for i in (25,33,51,57,76,84): clear[i]=nop
    parts['_lab_wall_clear']=(clear,
        {8:'_lab_wall_completion',10:'_lab_group_create',12:'_lab_group_enter',14:'_lab_group_enter',
         17:'_lab_wall_queue',18:'_lab_identity',38:'_lab_hold_nil19',43:'_lab_group_notify',
         44:'_lab_wall_queue_drop22',61:'_lab_group_hold21',66:'_lab_wall_images',68:'_lab_wall_ref8',
         87:'_lab_group_hold21',89:'_lab_wall_ref22',93:'_lab_wall_enqueue',
         95:'_lab_wall_unref8',97:'_lab_wall_unref8',98:'_lab_wall_unref22',
         100:'_lab_wall_unref8',102:'_lab_wall_unref8',103:'_lab_wall_unref21',104:'_lab_wall_unref19'},
        {21:('_lab_stack_class',16,16),27:('_lab_block_flags',9,'flags8'),
         31:('_lab_wall_notify',16,None),34:('_lab_descriptor',8,None),
         47:('_lab_stack_class',16,16),55:('_lab_wall_leave',16,None),
         58:('_lab_descriptor',8,None),72:('_lab_stack_class',16,16),
         80:('_lab_image_desc',9,None),82:('_lab_wall_disk',16,None)})
    # A nil completion returns directly. No external completion may run here.
    notify=list(b['purge'][111:117])
    notify[2:5]=[trap]*3
    parts['_lab_wall_notify']=(notify,{},{})
    parts['_lab_wall_leave']=(b['purge'][117:119],{1:'_lab_group_leave'},{})
    parts['_lab_wall_disk']=(frame('purge',119,150,26),
        {8:'_lab_default_manager',9:'_lab_fm_hold',13:'_lab_fm_remove',19:'_lab_fm_create',
         21:'_lab_group_leave',30:'_lab_wall_manager_drop'},{6:('_lab_fm_class',8,0)})
    move=frame('move',0,32,27)
    move[13:16]=[trap]*3
    move[16]=0xb4000016|(((13-16)&0x7ffff)<<5)
    parts['_lab_fm_move']=(move,{31:'_lab_move_file'},{})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_WALLPAPER').replace('restore_ranges','wallpaper_ranges')


def lines():
    return ['LIBKERNEL SB wallpaper 2 login checks, 1 login, 1 multi-user skip, 2 cache requests',
            'LIBKERNEL SB wallpaper 1 creation, 2 image clears, 2 directory resets, 2 group notifications',
            'LIBKERNEL SB wallpaper 3 Library scans, 2 matches, 12 move attempts, 8 moved, 4 missing',
            'LIBKERNEL SB wallpaper 7 stale destinations removed, 1 empty source set, 1 matching boot untouched',
            'LIBKERNEL SB wallpaper PTDefaults 1 creation, 9 flag updates, 1 archive reset']


def continuation(c,entry,result):
    info=result['wallpaper']
    info.update(executed=True,stop=1007,files=list(NAMES),provider='controlled session and guest ramfs',
                cache='PBUIWallpaperCache with guest image store and deferred group callbacks')
    def u(i): return audit.u32(c.read(entry+4*i,4),0)
    need(u(1008)==0xb40004d3,'Snapshot branch')
    pending={1012:'compareBuildVersion:withPrecision:',1019:'deleteAllSystemSnapshots',
             1023:'_setClearSystemAppSnapshotsWhenLoaded:',1034:'_setClearAllLegacySnapshotsWhenLoaded:',
             1048:'softwareUpdateDefaults',1051:'clearDeveloperInstallBrickAlerts',1054:'migrateAndRemoveOldDefaults'}
    for i,name in pending.items():
        stub=branch(entry+4*i,u(i))
        x,y,z=struct.unpack('<3I',c.read(stub,12))
        need(x&0x9f00001f==0x90000001 and y&0xffc003ff==0x91000021 and z>>26==5 and
             audit.string(c.read(page(stub,x)+(y>>10&4095),96),0)==name,'Next snapshot selector '+name)
    result['snapshots']={'executed':False,'selectors':[dict(word=i,selector=s) for i,s in pending.items()]}


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['wallpaper'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Wallpaper source '+key,'Unexpected wallpaper control failure '+str(exc))
            else: raise AssertionError('Accepted changed wallpaper input '+key)
    print('PASS',len(report['wallpaper']),'altered wallpaper ranges rejected')
