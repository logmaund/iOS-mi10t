"""24A446 user notification center and post-launch system service setup."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'launch':(68,'f79091a6cc0f4a283cbf4d7dfab1c2bd29929b7b21b4215ec5799488cd188657'),
    'initialize':(29,'606a7f7af8af4bf2561e993258fa2f837d248f031c02c834a53c5f147f8e23f7'),
    'start':(65,'d9e9ef6814f5bcbb125116caa6e3a62d116d123501bac79ac3b49e67195a7e1b'),
    'event':(152,'2dfce5ffa8e4df91319421bee3253ea85824068452b04d443a79fb5bbd84c8bb'),
    'done':(40,'73ccd1030ec9ad2ad1c3d189536ca44f925ea40e1e8e0d250285f0edda9046bf'),
    'destruct':(20,'87e2361afb7ce9c72e37760112662915e0e9191ddcb028b1531df69d834b0024'),
    'post':(72,'f69410a099cf7422544c626fac05ea400ffdb97fc3fd5db8f293c33114886d04'),
    'focus':(111,'07bf245e65f323d2334332f9661dd07e23ab32f3eb05d2b3cf51a54e5da685ed'),
    'service':(46,'fe29f1c33d15380cd748768678ffb9e35500eebba6ade76f633099437aee1c0d'),
    'configure':(76,'93d0e03e2d4c3f8b003e27e74fe947bb3d2b600f9f0b2361c6b7a3b8a0027a65'),
    'suppress':(90,'166ed706fbbc2179af76b63862c1772624c566218d4e419acb6834182d0ea245'),
    'menu':(37,'26a0545fea545b1ccc5fee28f3ef33a02d0818cb8ab052d2d6fcfeeffc4065e1'),
    'state':(36,'2ab3a3c42182762863593f6344f6555db0d37f6473fa36e0d6b12e55237d078a'),
    'resolve':(34,'a46fb579a274638b9dba89e0c33553d0bd5084744c3233cf2e8cc7691b7a5545'),
    'bind':(3,'1a10d0e13dcc25affdfa9f5d9193d003f2fc0f71c793435564bda9adeea9aded'),
    'scenes':(2,'19647f57f48e23c8730ecfc85bdce80bf67ce4eae56e82f97661432fa2018025'),
    'store':(2,'dfb556a413c8bda5332942d0202e8d5f1e52f45158aec3676294cf11ad5909cb'),
}

SELECTORS={
    'launch':{5:'initWithApplicationController:',13:'start',66:'_preparePostDidLaunchSystemServices'},
    'done':{7:'object',12:'defaultCenter',20:'removeObserver:name:object:',24:'removeObject:',26:'count'},
    'post':{13:'initWithSceneManager:',29:'initWithSceneStore:keyboardFocusController:systemUIScenesCoordinator:',
            40:'initWithSceneManager:'},
    'focus':{34:'initWithSceneProvider:',49:'arrayWithObjects:count:',54:'initWithEnforcers:',
             78:'initWithPolicyEnforcer:sceneControllerFactory:coalitionFactory:sceneProvider:sceneManager:uiKitDependencyProvider:visibilityGraphNavigator:',
             87:'setDelegate:'},
    'service':{20:'initWithSceneStore:',25:'setSystemUIScenesCoordinator:',
               35:'initWithKeyboardFocusController:sceneResolver:serviceListenerFactory:'},
    'configure':{50:'newKeyboardServiceListenerForDelegate:serviceQueue:',55:'activate'},
    'suppress':{40:'stringWithFormat:'},
    'menu':{20:'initWithEntitlement:',26:'sharedInstance',30:'setMenuBarDelegate:'},
    'state':{19:'initWithEntitlement:',25:'sharedInstance',29:'setStateDumpDelegate:'},
}
OFFSETS={'launch':[(6,1424)],'post':[(9,1440),(14,2208),(24,1856),(30,1280),(41,2224),(50,1024),(59,1072)]}
SERVICES=[('focus',6,'SBKeyboardFocusCoordinator',296,13),('service',20,'SBKeyboardFocusService',68,29),
          ('suppress',36,'SBKeyboardSuppressionManager',32,40),('menu',47,'SBMenuBarSystemService',16,None),
          ('state',56,'SBStateDumpService',16,None)]


def strings(s,ranges):
    def at(key,i): return ranges[key][0]+4*i
    for key,i,value in [('start',10,'com.apple.SBUserNotification'),('start',44,'SBUserNotificationCenter'),
                        ('focus',21,'KeyboardArbiter'),('focus',23,'DeferringGraph'),
                        ('configure',38,'com.apple.SpringBoard.SBKeyboardFocusService.serviceQueue')]:
        yield s.pair(at(key,i)),value
    yield s.ptr(s.ptr(s.pair(at('done',15)))+16),'SBUserNotificationDoneNotification'
    yield s.ptr(s.pair(at('suppress',38))+16),'SpringBoard - KeyboardSuppressionManager'
    yield s.ptr(s.ptr(s.ptr(s.pair(at('menu',17),8)))+16),'com.apple.springboard.menu-bar-service.toggle-visibility'
    yield s.ptr(s.pair(at('state',17))+16),'com.apple.springboard.statedump'


def inspect(lab,report):
    s=read_source(lab,PINS,'Notifications')
    did=report['composition']['did'][0]
    launch=s.code('launch',did+1179*4)
    app=s.named(report['uikit']['extra'][0],'SpringBoard')
    center=s.named(launch,'SBUserNotificationCenter')
    need(s.u(s.ro(center)+8)==32,'Center size')
    for key,sel in [('initialize',SELECTORS['launch'][5]),('start','start'),
                    ('done','_userNotificationDone:'),('destruct','.cxx_destruct')]:
        s.code(key,s.method(center,sel))
    def site(key,i): return s.ranges[key][0]+4*i
    s.code('event',s.pair(site('start',35)))
    need(s.q(s.pair(site('start',38))+8)==44,'Mach block size')
    post=s.code('post',s.method(app,SELECTORS['launch'][66]))
    for key,i,name,size,j in SERVICES:
        cls=s.named(post+i*4,name)
        need(s.u(s.ro(cls)+8)==size,'Service size '+name)
        s.code(key,s.method(cls,SELECTORS['post'][j] if j else 'init'))
        if key=='service': s.code('configure',s.method(cls,SELECTORS['service'][35]))
    resolver=s.named(site('service',9),'_SBKeyboardServiceSceneResolver')
    need(s.u(s.ro(resolver)+8)==24,'Resolver size')
    for key,sel in [('resolve','initWithSceneStore:'),('bind','setSystemUIScenesCoordinator:'),
                    ('scenes','systemUIScenesCoordinator'),('store','sceneStore')]:
        s.code(key,s.method(resolver,sel))
    for key,i,name in [('initialize',10,'SBUserNotificationCenter'),('done',10,'NSNotificationCenter'),
            ('focus',17,'SBKeyboardFocusSceneProvider'),('focus',30,'SBKeyboardFocusSceneSettingPolicyEnforcer'),
            ('focus',36,'SBAdditionalEnvironmentDeferralsPolicyEnforcer'),('focus',40,'SBKeyboardFocusPolicyEnforcerPipeline'),
            ('focus',45,'NSArray'),('focus',58,'_SBKeyboardFocusSceneControllerFactory'),
            ('focus',62,'_SBKeyboardFocusCoalitionFactory'),('focus',66,'_SBKeyboardFocusUIKitDependency'),
            ('service',27,'SBKeyboardServiceConnectionListenerFactory'),('configure',22,'SBKeyboardFocusService'),
            ('suppress',24,'NSMutableDictionary'),('suppress',36,'NSString'),('menu',14,'FBServiceClientAuthenticator'),
            ('state',14,'FBServiceClientAuthenticator'),('menu',24,'SBSystemServiceServer'),('state',23,'SBSystemServiceServer')]:
        s.named(site(key,i),name)
    for key,sites in SELECTORS.items():
        for i,sel in sites.items(): s.selector(site(key,i),sel)
    for key,sites in OFFSETS.items():
        for i,value in sites:
            need(s.u(s.pair(site(key,i),4))==value,f'Notifications offset {key} {i}')
    for addr,value in strings(s,s.ranges):
        need(s.string(addr)==value,'Notifications string '+value)
    for key,i in [('start',31),('suppress',50)]:
        need(s.q(s.pair(site(key,i),8))==0xc0000000,'Block flags '+key)
    s.selector(did+1247*4,'_initializeAndStartObservingDefaultsIfNecessary')
    need(set(PINS)==set(s.ranges),'Notification inventory')
    return s.ranges,s.words

def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['notification_center'],'Changed notification input')
    trap=0xd4200000
    def ref(name,reg=0,load=None): return ('_lab_nc_'+name,reg,load)
    def cls(name,reg=8): return ref(name+'_class',reg,0)
    def add(key,end,calls,refs=None,sign=(),unused=(),**groups):
        w=list(b[key])
        for a,z in unused: w[a:z]=[trap]*(z-a)
        for name,sites in groups.items():
            for i in sites:
                need(i not in calls,'Repeated binding '+key)
                calls[i]=name
        if arch=='baseline' and end is not None:
            need(w[0]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Notification frame '+key)
            w[0]=0xd503201f
            w[end]=0xd503201f if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=0xd503201f
        parts['_lab_nc_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})

    w,calls,refs=parts['_lab_ca_did']
    w=w[:1179]+list(b['launch'])+w[1179:]
    for start,skip,stop,release,trace in [(1193,1198,1211,1211,1217),(1218,1223,1236,1237,1243)]:
        w[skip:stop]=[trap]*(stop-skip)
        for i,fn in [(start,'st_log'),(start+1,'identity'),(start+3,'st_disabled'),
                     (release,'st_ignore'),(trace,'nc_trace')]: calls[i]='_lab_'+fn
    for i,fn in {1181:'nc_alloc',1184:'nc_initialize',1190:'ev_old8',1192:'nc_start',
                 1245:'nc_post'}.items(): calls[i]='_lab_'+fn
    refs.update({1179:cls('center'),1185:ref('center_offset',8,'offset')})
    parts['_lab_ca_did']=(w,calls,refs)
    init=('_lab_kit_init_sel',8,'add1')
    stack=('_lab_ev_stack',16,16)
    flags=('_lab_ev_block_flags',9,'flags')
    add('initialize',28,{8:'ws_arg19',16:'nc_super',21:'st_store',22:'st_ignore'},
        {10:ref('center_class',8),13:init})
    add('start',61,{14:'nc_checkin',16:'st_log',17:'identity',20:'st_disabled',22:'st_ignore',
        49:'nc_channel',52:'ev_old8',57:'nc_connect'},
        {7:ref('bootstrap',8,8),10:ref('name',1),25:stack,31:flags,35:ref('event',16),
         38:ref('descriptor',8),44:ref('label'),46:ref('lane',1,1)},sign=(29,37),unused=[(62,65)])
    # Only connection and cancellation callbacks. Receiving external messages is out of scope.
    add('event',151,{10:'ws_arg2',43:'nc_drop',144:'st_ignore'},
        {37:ref('task',8,8)},unused=[(16,37),(45,144)])
    add('done',35,{7:'nc_object',12:'ma_center',20:'nc_remove',21:'st_ignore',24:'ma_erase',
        26:'ma_count',30:'nc_empty',39:'st_ignore'},{10:ref('default_center',8,0),15:ref('note',8)},
        identity=[8,13])
    add('destruct',15,{},nc_clear=[7,10,19])
    add('post',67,{13:'nc_focus',19:'ev_old8',29:'nc_service',40:'nc_suppress',
        49:'nc_new_menu',58:'nc_new_state',71:'nc_last'},
        {6:cls('focus'),9:('_lab_rs_scene_offset',8,'offset'),14:ref('focus_offset',8,'offset'),
         20:cls('service'),24:ref('scenes_offset',8,'offset'),30:ref('service_offset',8,'offset'),
         36:cls('suppress'),41:ref('suppress_offset',8,'offset'),47:cls('menu'),50:ref('menu_offset',8,'offset'),
         56:cls('state'),59:ref('state_offset',8,'offset')},nc_alloc=[8,22,38],ev_old9=[35,46,55])
    add('focus',106,{14:'ws_arg2',25:'nc_feature',34:'nc_policy',49:'nc_array',50:'identity',
        54:'nc_pipeline',78:'nc_dependencies',80:'identity',87:'nc_delegate'},
        {10:('_lab_guard_cell',8,8),17:cls('provider'),21:ref('domain'),23:ref('graph',1),
         30:cls('policy'),36:cls('extra'),40:cls('pipeline'),45:cls('array'),58:cls('factory'),
         62:cls('coalition'),66:cls('uikit'),94:('_lab_guard_cell',9,9)},
        unused=[(107,111)],nc_alloc=[19,32,38,42,60,64,68],st_ignore=[56,57,82,83,84,88,89,90,91,92])
    add('service',45,{11:'ws_arg4',13:'ws_arg19',15:'ws_arg20',18:'nc_alloc',20:'nc_resolve',
        25:'nc_bind',29:'nc_alloc',35:'nc_configure'},
        {9:ref('resolver_class',8,22),27:cls('listener')},st_ignore=[22,26,37,38,39])
    add('resolve',30,{9:'ws_arg19',18:'nc_super',23:'st_store',24:'st_ignore'},
        {12:ref('resolver_class',8),15:init},unused=[(31,34)])
    add('bind',None,{2:'nc_link'})
    add('store',None,{})
    add('scenes',None,{})
    add('configure',66,{13:'ap_arg24',15:'ws_arg23',17:'ws_arg21',28:'nc_super',43:'nc_queue',
        50:'nc_listener',55:'nc_activate'},{22:ref('service_class',8),25:init,38:ref('queue_name')},
        unused=[(67,76)],st_store=[33,36],ev_old8=[46,53],st_ignore=[56,57,58])
    add('suppress',86,{9:'ws_arg21',17:'nc_super',23:'st_store',26:'nc_alloc',29:'ev_old8',32:'nc_weak',
        35:'st_x8',40:'nc_format',41:'identity',62:'nc_copy',67:'nc_record',68:'identity',71:'ev_old8'},
        {11:ref('suppress_class',8),14:init,24:cls('dict'),33:ref('lane',8,8),36:cls('text'),38:ref('title',2),
         44:stack,50:flags,54:ref('diagnostic',16),57:ref('descriptor',8),63:ref('lane',0,0),73:ref('lane',8,8)},
        sign=(48,56),unused=[(87,90)],st_ignore=[72,75,80],nc_destroy=[77,79])
    for key,delta in [('menu',1),('state',0)]:
        entitlement=ref('menu_cell',8,8) if delta else ref('state_name',2)
        add(key,35+delta,{11:'nc_super',16:'nc_auth',19+delta:'nc_entitlement',22+delta:'ev_old8',
            25+delta:'nc_server',26+delta:'identity',29+delta:'nc_'+key+'_delegate',30+delta:'st_ignore'},
            {5:ref(key+'_class',8),8:init,14:cls('auth'),17:entitlement,23+delta:cls('server')})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_NOTIFICATION_CENTER').replace('restore_ranges','notification_center_ranges')


def lines():
    return ['LIBKERNEL SB user notifications 4 centers, 4 application links, 4 channels, 4 XNU receive rights released',
            'LIBKERNEL SB user notifications 4 failed check-ins isolated, 8 completions, 4 collection releases',
            'LIBKERNEL SB keyboard focus 4 coordinators, 2 pipelines, 2 deferring graphs, 4 scene stores',
            'LIBKERNEL SB keyboard services 4 listener activations, 4 suppression monitors, 8 weak slots cleared',
            'LIBKERNEL SB post-launch 4 menu bar delegates, 4 state dump delegates, 8 entitlement requests']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['user_notifications']=dict(block.pop('next'),executed=True,slot=1424,start=1192,
                                      transport='guest receive right',external_messages=False)
    block.update(stop=1247,post_services=dict(word=1245,executed=True,services=[item[2] for item in SERVICES]),
        next=dict(word=1247,owner='SpringBoard',selector='_initializeAndStartObservingDefaultsIfNecessary',executed=False))


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        return bytes([data[0]^1])+data[1:] if (base,n)==(address,size) else data
    s=read_source(lab,PINS,'Notifications')
    ranges=report['notification_center']
    checks=[(a,n,'Notifications source '+key) for key,(a,n,_) in ranges.items()]
    for key,sites in SELECTORS.items():
        for i,sel in sites.items():
            stub=s.target(ranges[key][0]+4*i)
            checks.append((s.pair(stub),160,'Notifications selector '+sel))
    for key,sites in OFFSETS.items():
        for i,_ in sites:
            checks.append((s.pair(ranges[key][0]+4*i,4),4,f'Notifications offset {key} {i}'))
    for addr,value in strings(s,ranges):
        checks.append((addr,160,'Notifications string '+value))
    unique={}
    for address,size,expected in checks:
        unique.setdefault((address,size),expected)
    for (address,size),expected in unique.items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc: need(str(exc)==expected,'Unexpected notification control '+str(exc))
            else: raise AssertionError('Accepted altered input '+expected)
    print('PASS',len(unique),'altered notification inputs rejected')
