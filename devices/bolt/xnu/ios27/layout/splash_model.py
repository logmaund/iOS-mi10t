"""Display selection, SplashBoard requests, application library and scene hosting."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'controller':(37,'50eb40dc7d2b3be3fb240897e34aa59b04a2964b4e9c9a023105c0ee50f4fcb8'),
    'launch':(3,'84aa300fc2588cb2b4868f6ae1631170bc1c0ce547dd1cc92c84cf266f16624e'),
    'main':(19,'d125587e7d037339fb5c34f9b5fda340407883f6bc906bba924c2f4bd775cb2e'),
    'config':(70,'e21b403d97b8719c2f1475f899343a59fff8a4057d3b86569ebc03be0e9b9d8a'),
    'provider':(38,'e3c362da933a4c01d136ffef219a9eb3cd3001a9ee6773a053a590864a8e09e8'),
    'requests':(231,'8b04c4284e916eb16f39bee908d0b1516c28c8499dcd56d917642fe11ae11b68'),
    'splash':(2,'396103e92f99fe9ecd9b6ffdf6f658d57bb7d4d463ede29a1dddc35dcc942d12'),
    'xb':(79,'a36aed3ce661f2c3f3236f9e9db33294de8d69ebcaded77f619720ec942033c8'),
    'getapp':(2,'c0b9896d6c3d8aacf384c0d0cf5d897e84f621efe31cc89c980be348eb9c6614'),
    'observer':(369,'9a26fbb1af40ece20adf39372b09e772a10eda00c699b95ae6b91ed516c70f37'),
    'add':(2,'a88f181993b442ca709d2bf0c68cf09536b5ed234314c6b9c9014674ecfa0827'),
    'remove':(2,'81831da586c9c48caab8068a0dcda4be344da783f2ab2d8dfec1464fde9905a8'),
    'addph':(2,'039418f2bfb7fa54c37f566d171ac94fab2e0c59f36facf3393df976fbdad517'),
    'removeph':(2,'d25812788f5768e02e1124f79324df7d9d352197a76ec883408ff82966963443'),
    'insert':(29,'898172a72044ea10ec2ad7d4a6b0004c917924872e36878fb83421f46acd82b2'),
    'erase':(4,'e92695671dc4bbd513df7269af97274a7c19d5900896cbc2a6a9f7d63afddcff'),
    'placeholders':(2,'3b0b0e42c8c41aff408d0e7d3318d3bfe1ce7f00183bbb92800cac26293694a4'),
    'start':(11,'337cbc0e339a0435e586f2f21d9369fb22f77335de54f5933b18c4193f372f04'),
    'once':(5,'665ea7be1c7383701c5895ff5f63d48adb9b8810a2269c927434ea6cb14d8872'),
    'make':(15,'f9fde1dda877396850e0c3897e569919b8bfb83d02552260b4dd31d35bda91cb'),
    'host':(40,'dc4a149639f405912dc40896ad9df066db69498e05ca6b78f1945e6fababbca4'),
    'service':(95,'df43c5e777d8f7c4d14dbff440d90e2ac80935b0db55c3c74c04c73d0c3dc8fe'),
    'listen':(33,'31e3a0e549691e220270f5c22c692cb5755daeb9027ac633cedd1e386836f2bf'),
    'delegate':(43,'e7e4b41bd3a1f68ae328c02491436a781206cf12704c5b3bf9ba2fe91cbb3749'),
    'mods':(219,'8467bfde29eaf799b5d0a1b5e14dcd8021725df7a6972a8e75646784778d44f4'),
    'modifier':(49,'b61bb33489e74ea1a6688abbf84c2a9d504439de92ae8142c047690cc21bce0b'),
    'event0':(23,'1032e84b570ac15c8e0ba1a4983c86b5a6e8a30197bb341620a24beab557e3de'),
    'event1':(23,'33b5bbb25fe9ecf1d28a6a606ffb3b1a2e929f6c9d82160adfe82e85fb8622ef'),
    'event2':(23,'42225d9f061a78eb60096486432e1c51da2bb1da57a6b45409a518d73ab6b828'),
    'event3':(23,'cbc5388dde9bbddc2fb854fbd175ca97b11732fdddf0b7976fa806adf4204ca4'),
    'event4':(23,'5aa82b01ef7bd6ce8f49e84686ef2da6d9c505c719b601ca96469b23f639641c'),
    'event5':(23,'a2a813d1f5c1d0bf3c76d3cdaada8fcdf518eb07b3eed6ca3340a004f92600bd'),
    'event6':(23,'0215a245ad6a7a287cad28331e46964b9553bf2a7998866c9ac249638738b1fb'),
    'event7':(20,'bf6ae658d4b4d66e3c26dbe3f0998356570f219e04021e7996d3bab8c503bcfe'),
}

EVENTS=['AddPlaceholders','CancelPlaceholders','AddApplications','ReplaceApplications',
        'UpdateApplications','RemoveApplications','DemoteApplications','ChangeNetworkUsage']
BLOCKS=[92,116,138,160,184,206,228,250]
SUBSCRIBE=[103,125,147,171,193,215,237,261]
MODIFIERS='settingsModifiersForClientProcessIdentity:hostedBy:'
SERVICE='com.apple.uis.scene-hosting-external-settings-modifier-service'


def inspect(lab,report):
    s=read_source(lab,PINS,'Splash')
    m,code=s.method,s.code
    init=report['controller']['controller'][0]
    did=report['composition']['did'][0]
    code('controller',init+187*4)
    code('launch',did+98*4)
    manager=s.named(init+187*4,'FBDisplayManager')
    monitor=s.ptr(manager+8)
    code('main',m(s.ptr(manager),'mainConfiguration'))
    code('config',m(monitor,'mainConfiguration'))
    child=s.named(init+192*4,'SBSplashBoardController')
    xb=s.ptr(child+8)
    provider=s.named(init+196*4,'SBSplashBoardLaunchRequestProvider')
    def method(key,cls,name,caller,index):
        s.selector(caller+index*4,name)
        return code(key,m(cls,name))
    method('provider',provider,'initWithApplicationController:displayConfiguration:',init,201)
    req=code('requests',m(provider,'launchRequestsForApplication:withCompatibilityInfo:defaultLaunchRequests:'))
    prefix='initWithMainDisplayConfiguration:applicationProvider:launchRequestProvider:'
    wrapper=method('splash',xb,prefix,init,207)
    s.selector(wrapper+4,prefix+'configureVolumeMaintenance:')
    full=code('xb',m(xb,prefix+'configureVolumeMaintenance:'))
    need(s.named(full+21*4,'XBApplicationController')==xb,'Splash superclass')
    code('getapp',m(xb,'applicationProvider'))
    owner=s.named(init+212*4,'SBApplicationLibraryObserver')
    ob=method('observer',owner,'initWithAppLibrary:splashBoardController:',init,217)
    for key,sel in [('add','addApplicationLifecycleObserver:'),('remove','removeApplicationLifecycleObserver:'),
                    ('addph','addPlaceholderLifecycleObserver:'),('removeph','removePlaceholderLifecycleObserver:'),
                    ('insert','_addObserver:table:'),('erase','_removeObserver:table:'),('placeholders','placeholders')]:
        code(key,m(owner,sel))
    s.selector(init+223*4,'addApplicationLifecycleObserver:')
    for i,(kind,site,call) in enumerate(zip(EVENTS,BLOCKS,SUBSCRIBE)):
        body=code('event'+str(i),s.pair(ob+site*4))
        s.selector(ob+call*4,'observeDid'+kind+'WithBlock:')
        s.selector(body+(10 if i==7 else 12)*4,'_did'+kind+':')
    singleton=s.named(did+98*4,'SBSceneHostingExternalSettingsModifierServiceSingleton')
    start=method('start',s.ptr(singleton),'startService',did,100)
    once=code('once',s.target(start+8*4))
    need(s.pair(once)==s.pair(start,8),'Scene once token')
    make=code('make',s.ptr(s.pair(once+8)+16))
    delegate=s.named(make+12,'SBSceneHostingExternalSettingsModifierServiceDelegate')
    host=code('host',m(delegate,'init'))
    service=s.named(host+60,'UISSceneHostingExternalSettingsModifierService')
    sv=method('service',service,'initWithCalloutQueue:',host,26)
    listen=code('listen',s.pair(sv+58*4))
    setter=method('delegate',service,'setDelegate:',host,33)
    need(s.string(s.pair(setter+24*4))==MODIFIERS,'Scene delegate selector')
    service_id=s.pair(sv+32*4,8)
    need(s.pair(listen+17*4,8)==service_id and s.string(s.ptr(s.ptr(service_id)+16))==SERVICE,
         'Scene service identifier')
    mods=code('mods',m(delegate,MODIFIERS))
    need(s.pair(req+88*4)==s.pair(mods+75*4)==s.pair(mods+98*4),'SpringBoard singleton')
    classic=s.named(mods+173*4,'_UISceneClassicModeExternalSettingsModifier')
    modifier=method('modifier',classic,'initWithMainDisplayConfiguration:maximumPortraitSize:cornerRadiusConfiguration:',mods,180)
    need([s.u(s.pair(modifier+104)+i) for i in (0,4,8)]==[8,16,32],'Classic modifier slots')
    for cls,size in [(manager,82),(child,49),(provider,24),(owner,64),(delegate,16),(service,44),(classic,40)]:
        need(s.u(s.ro(cls)+8)==size,'Splash object size')
    for key,site,selector in [
        ('main',4,'sharedInstance'),('main',7,'mainConfiguration'),('config',36,'isMainRootDisplay'),
        ('requests',84,'applicationWithBundleIdentifier:'),('requests',114,'isClassic'),
        ('requests',165,'defaultLaunchingSizeForDisplayConfiguration:'),('requests',167,'setReferenceSize:'),
        ('requests',171,'addObject:'),('observer',268,'allPlaceholders'),('observer',296,'setObject:forKey:'),
        ('service',72,'listenerWithConfigurator:'),('service',78,'activate'),
        ('listen',15,'setDomain:'),('listen',20,'setService:'),('listen',23,'setDelegate:'),
        ('mods',37,'processForIdentity:'),('mods',44,'isExtensionProcess'),
        ('mods',95,'mainConfiguration'),('mods',110,'windowSceneForDisplayIdentity:')]:
        s.selector(s.ranges[key][0]+4*site,selector)
    s.named(did+101*4,'SBHardwareButtonService')
    need(s.string(s.ptr(s.pair(init+225*4)+16))=='com.apple.springboard.appIconVisibilityPreferencesChanged',
         'Next application observer notification')
    need(set(PINS)==set(s.ranges),'Splash inventory')
    return s.ranges,s.words

def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['splash'],'Changed Splash input')
    base=arch=='baseline'
    nop,trap=0xd503201f,0xd4200000
    def add(key,w,calls,refs=None):
        parts['_lab_dp_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})
    def frame(key,end,sign=(),begin=0):
        w=list(b[key])
        if base:
            need(w[begin]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Splash frame '+key)
            w[begin]=nop
            w[end]=nop if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=nop
        return w
    def ref(name,reg=0,load=None): return ('_lab_dp_'+name,reg,load)
    guard=('_lab_guard_cell',8,8)
    guard9=('_lab_guard_cell',9,9)
    sel=('_lab_kit_init_sel',8,'add1')
    stack=('_lab_ev_stack',16,16)
    app=('_lab_ev_app',8,None)
    def redirect(w,idx,target):
        w[idx]=(w[idx]&~0xffffe0)|((target-idx)<<5)
    # Keep the controller's local return and retarget the unsupported branches to its new end.
    w,calls,refs=parts['_lab_st_controller']
    w=w[:187]+list(b['controller'])+w[187:]
    for i in (13,23,177,186): redirect(w,i,len(w)-1)
    calls.update({i:'_lab_'+fn for i,fn in {
        189:'dp_main',190:'identity',194:'dp_alloc',198:'dp_alloc',201:'dp_provider',
        207:'dp_splash',210:'ev_old8',211:'st_ignore',214:'dp_alloc',217:'dp_observer',
        220:'ev_old8',223:'dp_add'}.items()})
    refs.update({187:ref('display_class'),192:ref('splash_class'),196:ref('provider_class'),212:ref('observer_class')})
    parts['_lab_st_controller']=(w,calls,refs)
    w,calls,refs=parts['_lab_ca_did']
    calls[100]='_lab_dp_start'
    refs[98]=ref('singleton_class')
    parts['_lab_ca_did']=(w[:98]+list(b['launch'])+w[98:],calls,refs)

    add('main',frame('main',14),{4:'dp_shared',5:'identity',7:'dp_config',8:'identity',10:'st_ignore',18:'identity'})
    w=frame('config',64)
    w[32]=w[69]=trap
    add('config',w,{15:'dp_displays',16:'identity',21:'dp_enum',36:'dp_root',45:'dp_enum',
                    49:'ws_arg21',51:'st_ignore',68:'identity'},{7:guard,53:guard9})
    add('provider',frame('provider',37),{10:'ws_arg21',12:'ws_arg20',20:'dp_super',25:'st_store',
        28:'st_store',29:'st_ignore',30:'st_ignore'},{14:ref('provider_class',8),17:sel})
    add('splash',b['splash'],{1:'dp_xb'})
    w=frame('xb',78)
    w.append(trap)
    add('xb',w,{15:'identity',17:'identity',19:'identity',27:'dp_super',32:'st_store',
        34:'dp_main_display',37:'dp_external',41:'st_store',44:'st_store',48:'dp_center',
        49:'identity',58:'dp_observe_rotation',59:'st_ignore',61:'dp_orientation',63:'dp_cleanup',
        66:'dp_maintenance',67:'st_ignore',68:'st_ignore',69:'st_ignore'},
        {21:ref('xb_class',8),24:sel,46:ref('center_class'),51:ref('rotation',3),53:ref('notification',8)})
    add('getapp',b['getapp'],{})
    # Phone idiom, original default requests, optional classic size adjustment.
    w=frame('requests',225)
    for a,z in [(32,35),(38,44),(109,113),(127,162),(174,193)]: w[a:z]=[trap]*(z-a)
    w[74]=w[230]=trap
    add('requests',w,{17:'ws_arg2',19:'ws_arg20',23:'dp_empty',24:'identity',29:'dp_family',36:'dp_false',
        46:'dp_device',47:'identity',49:'dp_idiom',54:'st_ignore',58:'ws_arg23',63:'dp_enum',
        79:'dp_bundle',80:'identity',84:'st_lookup',85:'identity',87:'st_ignore',91:'dp_windows',
        92:'identity',94:'dp_embedded',95:'identity',97:'dp_switcher',98:'identity',101:'dp_treatment',
        104:'st_ignore',105:'st_ignore',106:'st_ignore',114:'dp_classic',119:'dp_edges',120:'identity',
        122:'dp_insets',123:'identity',125:'st_ignore',165:'dp_size',167:'dp_resize',168:'st_ignore',
        171:'dp_append',193:'st_ignore',201:'dp_enum',205:'st_ignore',206:'st_ignore',208:'st_ignore',
        229:'identity'},{13:guard,21:ref('array_class'),44:ref('device_class'),88:app,116:ref('edges_class'),210:guard9})

    for key in ('add','remove','addph','removeph'):
        add(key,b[key],{1:'dp_'+('insert' if key.startswith('add') else 'erase')})
    add('insert',frame('insert',24),{6:'ws_arg2',8:'ws_arg19',14:'dp_contains',18:'dp_insert_member',
        19:'st_ignore',28:'st_ignore'})
    add('erase',b['erase'],{2:'dp_remove_member'})
    add('placeholders',b['placeholders'],{1:'dp_values'})
    signs=[86]+[n-4 for n in BLOCKS[1:]]+[n+2 for n in BLOCKS]
    w=frame('observer',368,signs)
    w[285]=trap
    w.extend([trap]*3)
    calls={17:'ws_arg23',19:'ws_arg22',23:'dp_thread',31:'dp_trace',38:'dp_super',46:'dp_queue',
        49:'ev_old8',52:'dp_alloc',55:'ev_old8',59:'dp_table',60:'identity',63:'ev_old8',66:'dp_table',
        67:'identity',70:'ev_old8',73:'st_store',76:'st_store',79:'dp_weak',268:'dp_all',269:'identity',
        274:'dp_enum',290:'dp_bundle',291:'identity',296:'dp_index',297:'st_ignore',305:'dp_enum',
        308:'st_ignore',311:'dp_profile',312:'identity',315:'dp_register',316:'st_ignore',
        348:'dp_trace',350:'st_ignore',352:'st_ignore'}
    for i in (318,320,323,326,329,332,335,338,340): calls[i]='dp_destroy'
    refs={13:guard,21:ref('thread_class'),32:ref('observer_class',8),35:sel,41:ref('queue_name'),
        43:ref('attributes',2),50:ref('dict_class'),56:ref('tables',19,'dp_tables'),
        88:('_lab_ev_block_flags',8,'st_double8'),95:ref('descriptor',23),
        163:ref('descriptor',19),253:ref('descriptor',8),309:ref('profile_class'),354:guard9}
    for i,(site,call) in enumerate(zip(BLOCKS,SUBSCRIBE)):
        refs[82 if not i else site-8]=stack
        refs[site]=ref('event'+str(i),16)
        calls[call-3]='dp_copy'
        calls[call]='dp_subscribe'
        calls[call+2]='st_ignore'
        key='event'+str(i)
        if i<7:
            add(key,frame(key,18),{6:'st_x1',9:'st_load',12:'dp_deliver'+str(i),13:'st_ignore',22:'st_ignore'})
        else:
            add(key,frame(key,15),{7:'st_load',10:'dp_deliver7',19:'st_ignore'})
    add('observer',w,calls,refs)

    add('start',frame('start',10,begin=5),{8:'dp_once'},{0:ref('token',8,8)})
    add('once',b['once'],{4:'dp_run_once'},{0:ref('token'),2:ref('make',1)})
    add('make',frame('make',10),{5:'dp_create',14:'dp_publish'},
        {3:ref('host_class'),6:ref('shared_host',8,'replace')})
    add('host',frame('host',39),{12:'dp_super',17:'dp_alloc',21:'dp_mainqueue',22:'identity',
        26:'dp_service',29:'ev_old8',30:'st_ignore',33:'dp_delegate'},
        {6:ref('host_class',8),9:sel,15:ref('service_class'),19:ref('queue_class')})
    w=frame('service',94,(52,60))
    redirect(w,40,95)
    w.append(trap)
    add('service',w,{11:'ws_arg23',20:'dp_super',26:'st_store',29:'dp_bootstrap',30:'identity',
        35:'dp_domains',36:'identity',38:'dp_count',42:'dp_any',43:'identity',65:'ws_arg19',
        68:'ws_arg21',72:'dp_listener',73:'identity',76:'ev_old8',78:'dp_activate',
        **{i:'st_ignore' for i in (80,82,83,84,85,86)}},
        {14:ref('service_class',8),17:sel,27:ref('bootstrap_class'),32:ref('service_id',24),
         45:ref('listener_class',24),48:stack,54:('_lab_ev_block_flags',9,'flags'),58:ref('listen',16),
         61:ref('descriptor',8)})
    add('listen',frame('listen',28),{7:'st_x1',10:'dp_identifier',11:'identity',15:'dp_setdomain',
        16:'st_ignore',20:'dp_setservice',23:'dp_setdelegate',32:'st_ignore'},{17:ref('service_id',2)})
    w=frame('delegate',38)
    redirect(w,16,43)
    w.append(trap)
    add('delegate',w,{9:'ws_arg20',13:'dp_lock',23:'st_store',27:'dp_responds',32:'dp_unlock',
        42:'st_ignore'},{24:ref('mod_sel',1)})
    w=frame('mods',214)
    w.append(trap)
    w[120:131]=[trap]*11
    add('mods',w,{15:'ws_arg2',17:'ws_arg20',21:'dp_manager',25:'dp_pid',28:'dp_forpid',
        33:'dp_manager',37:'dp_process',44:'dp_extension',47:'dp_bundle',53:'dp_proxy',56:'dp_parent',
        61:'dp_type',67:'dp_equal',72:'dp_bundle',78:'dp_apps',83:'st_lookup',90:'identity',91:'dp_classic',
        95:'dp_main',101:'dp_windows',105:'dp_display_id',110:'dp_scene',113:'dp_switcher',117:'dp_treatment',
        137:'dp_retain_display',148:'dp_size',152:'dp_mode',155:'identity',156:'dp_metrics',163:'dp_alloc',
        169:'dp_corners',175:'dp_alloc',180:'dp_modifier',185:'dp_single',218:'identity',
        **{i:'identity' for i in (22,29,34,38,48,54,57,62,73,79,84,96,102,106,111,114,170,186)},
        **{i:'st_ignore' for i in (31,40,59,69,86,140,141,143,145,172,188,189,191,193,194,196,197,198,199,200,201,202)}},
        {19:ref('managers',23,'dp_managers'),50:ref('plugin_class'),64:ref('type_cell',8),
         75:app,93:ref('display_class'),98:app,161:ref('corner_class'),173:ref('modifier_class'),182:ref('set_class')})
    add('modifier',frame('modifier',48),{13:'ws_arg22',15:'ws_arg20',23:'dp_super',31:'st_store',
        38:'st_store',39:'st_ignore',40:'st_ignore'},{17:ref('modifier_class',8),20:sel,26:ref('offsets',24)})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def lines():
    return ['LIBKERNEL SB display 4 main selections, 4 absent checks, 4 SplashBoard controllers',
            'LIBKERNEL SB requests 4 empty lists, 8 default requests, 4 classic sizes',
            'LIBKERNEL SB library 32 subscriptions, 32 callbacks, 12 indexed placeholders, 8 removals',
            'LIBKERNEL SB hosting 4 listeners, 4 repeated starts, 4 modifiers, 12 negative cases']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['main_display']=dict(block.pop('controller_next'),executed=True)
    block['scene_hosting']=dict(block.pop('next'),executed=True)
    block['controller_next']=dict(word=224,executed=False,
        notification='com.apple.springboard.appIconVisibilityPreferencesChanged')
    block['next']=dict(word=101,owner='SBHardwareButtonService',executed=False)
    block.update(stop=101,controller_stop=224,application_observer_return=True,
                 display_source='local phone display fixtures',listener='synchronous guest service',
                 observer_events=EVENTS)


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_SPLASH').replace('restore_ranges','splash_ranges')


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        if (base,n)!=(address,size): return data
        return bytes([data[0]^1])+data[1:]
    for key,(address,size,_) in report['splash'].items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Splash source '+key,'Unexpected Splash control failure '+str(exc))
            else: raise AssertionError('Accepted changed Splash input '+key)
    print('PASS',len(report['splash']),'altered Splash ranges rejected')

    # These fields live outside the instruction ranges and need their own controls.
    s=read_source(lab,PINS,'Splash')
    ranges=report['splash']
    slots=s.pair(ranges['modifier'][0]+26*4)
    service_id=s.pair(ranges['service'][0]+32*4,8)
    observer=ranges['observer'][0]
    checks=[(slots+i,4,'Classic modifier slots') for i in (0,4,8)]
    checks.extend([
        (s.ptr(s.ptr(service_id)+16),160,'Scene service identifier'),
        (s.pair(ranges['delegate'][0]+24*4),160,'Scene delegate selector'),
        (s.ro(s.ptr(s.pair(observer+32*4,8)))+8,4,'Splash object size')])
    for i,site in enumerate(SUBSCRIBE):
        stub=s.target(observer+site*4)
        checks.append((s.pair(stub),160,'Splash selector observeDid'+EVENTS[i]+'WithBlock:'))
    for address,size,expected in checks:
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)==expected,'Unexpected Splash metadata failure '+str(exc))
            else: raise AssertionError('Accepted modified Splash metadata '+expected)
    print('PASS',len(checks),'altered display, observer and scene metadata fields rejected')
