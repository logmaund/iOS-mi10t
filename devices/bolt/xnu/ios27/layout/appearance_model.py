"""Display appearance, screenshot service, user session and local port setup in 24A446."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'launch':(169,'99a744f88111532ac0a8266e270ab382461a6703ab5422e0f22ce6b9da587a24'),
    'observer':(61,'fa0498a6b7a3fdac15895b025e8242778b3f368446b53588f310c8c1f4bc16be'),
    'options':(5,'17632ab9089e55013bfab867f6689672dd3d36c699e50770622a1fe8ef96057b'),
    'configure':(54,'b3e0530a485eafb56cdab2cfa60b9b9d1f0ed335354ddd27ab024df056d71813'),
    'start':(74,'48e706375a8057225ec2020eb9438353f278972716a972ff6aa2e7fb70eafefe'),
    'cancel':(14,'62d587cf38feb9182de3042a05ac3b43223f69e16928b45e3f7451c5831ce05d'),
    'receive':(55,'19d137f5fa5682bbdae326d37093da9073494312cb0912e33c2deb883f8ff04a'),
    'update':(25,'5d381c9b7aae13406a49e2944e1177741e64db0484cdcb6263ec9cf6cb3bc0fc'),
    'completion':(43,'9c77e753bd5a0ac5cdd21668dfaf5e61b04b9a788df5f0750728ce5b4bd6c5ca'),
    'finish':(31,'90b803a524fc7507d98d4a9351db97d4f2d640caadeacbc535fe630eaf2fd714'),
    'capture':(196,'d3a05239ccede9bc1fd3c6853da7d46e50fc30e28b889e76356b54ca7e68abf3'),
    'release':(53,'639122990d9907d2cf7aef675e413db0d01316a274b7716b943cfa8b3139b32d'),
    'layout':(59,'58e05646df7bbca71f6a4e63231f23964fc258a30801060046ba2aab93074808'),
    'timeout':(6,'66213f11e951c08569a21b4047cedf130c33022da4ab48a81479f42b91b72cd5'),
    'recap':(152,'ddab7f96a18b18f8f05b42fce1cc7b7b56acf80f12c9fc5032302014cfab4fa2'),
    'snapshot':(75,'d9177d00fdb71966619adb99ad1e59e88b7056d26477cfb9a3feb2e46c801606'),
    'remote':(25,'a5bd6c0c24bfdc084e6e3876342daa345e463e150555aa76b5e9f7d50f0f24d3'),
    'supplement':(25,'eb47f953ac2f9d1eb5ff07c522b35166bfc3b141fee3b5fb4105b5f82bcebf96'),
    'server':(41,'dd36dae6d2161d5f5892761f252f91108db870995b6e7dfdeb15fe06de1520a7'),
    'window':(142,'460d3ecac71f9ee5014da705de03e14d541909ee93eb5d2b31dc3014c055c428'),
    'backlight':(130,'d341d09fbaf5277537fe38b3881790e7f4dbd20a0c8fd7824f2726e0953ba85e'),
    'bundle':(42,'cf62fbeef0612805743dc055602fbd539808ec09a319bc39b58933aa69c0ba70'),
    'current':(2,'89c8718efb7095529c985a9c51e422490408af5fd902b3c2b27a920e6cf55046'),
    'session':(31,'ea72145631212f2841a3ac9775aaf67600dbb847d1312f3c0ac3f2c9b78e97c4'),
    'bind':(80,'50fdaf4a44c2a7fbd53e628236814cb2bcb9d61c265520e7db369afde61e691c'),
    'checkin':(11,'75bb59f102ba817e40adc9772e65db37a80224bde4d3010a7bdeac2716b372de'),
    'once':(5,'cbc6443fa5d0cded5b70cbbc8095c5c84a3667815876eba056625ee9883c5d06'),
    'ports':(92,'cbb176a2def889007039a4b1e53d2290263fcb672d0996a30bb961bfeb0fc08b'),
    'install':(22,'4df13327f706890da40cc32439119aeabf3a96d895619819140847def8aba06a'),
    'observing':(2,'04d63990d737e9b1c54f43eb89304f2b27873d85e0b71a0f00dd4109dbb6e578'),
    'publisher':(2,'bd237e5d99f6462770946dd64c9d5273577f92aeb78154ba485fef49e0d73851'),
    'token':(2,'f289023bfc90be5c90aa1a98a40c5b356af639e69af0399f5914b2202364955c'),
    'date':(2,'dfb556a413c8bda5332942d0202e8d5f1e52f45158aec3676294cf11ad5909cb'),
    'setdate':(3,'6b6e062203fbbbfa5d91d25e0a62237aa789ee531d142919887c7edb031bf064'),
    'multi':(2,'3ffaf3ad693de79e40e499bb30116293fd005858bf1a587eb0f79dd736db6b73'),
    'login':(2,'ab6661dc526186761292a67ad2107115ea9f3e2b8f91d105f8ed2a15eff6711d'),
    'type':(24,'9e7f39d9d53540f174cdd58845901634cc2b4967f125666515c0d91aa5b02652'),
    'user':(21,'86dbab643ef646057a7bad7382f0ed713f03b353cbb205e1532295080deda4c3'),
    'service_set':(5,'7656b6507fa5dc42a87bcfd8bb68dd221e2a4021356825999255b12bc8bf7645'),
    'service_get':(13,'6ac14b10620a4a139df179c7227e37b68568a062a83de64065ae9bf4e79507ab'),
    'screen_set':(5,'60fe365c852ed458be21d050f5f88b91e92325add818648c97806ef887e7c939'),
    'screen_get':(13,'4dd7ffb3d79b229dc11362e1eeb8eecbda5cc99b739f7c3a61fc11f8b863cded'),
    'capture_set':(3,'2dbea427268de9a116c2b9f81fd75365afb5efcaaa0e049b660afcbf9fe02f93'),
    'capture_get':(11,'e0152f399f2bc58608c1fc202c16e79aa5e42f05d70aeabc798d109dd5320a99'),
    'screens':(2,'549a99b47ba9b89d58913e5132af54a8d05a4bb622497e47d4094590b15f121d'),
}

PORTS=['com.apple.springboard.'+s for s in ('services','blockableservices','backgroundappservices')]
SELECTORS={
    'launch':{51:'initWithRestartManager:applicationController:',114:'checkInPorts'},
    'observer':{19:'Device',22:'Display',25:'Appearance',42:'publisherWithUseCase:options:',53:'_startObserving'},
    'start':{8:'isObserving',57:'sinkWithCompletion:shouldContinue:'},
    'receive':{41:'isObserving'},'update':{8:'timestamp',10:'dateWithTimeIntervalSinceReferenceDate:',
        15:'setLastAppearanceChangeTimestamp:'},'cancel':{6:'cancel'},
    'capture':{39:'initWithDelegate:',51:'setDelegate:',54:'setUserInteractionEnabled:',
        64:'configurationForDefaultMainDisplayMonitor',125:'setTransitionHandler:',129:'monitorWithConfiguration:',168:'startRecap'},
    'layout':{9:'elements',12:'firstObject',15:'bundleIdentifier',39:'stringWithFormat:'},
    'window':{22:'setDisableUpdateMask:',40:'setWindowLevel:',55:'setRootViewController:',69:'beginObserving'},
    'bundle':{5:'_currentDisplayLayout',21:'objectAtIndexedSubscript:'},'current':{1:'currentLayout'},
    'bind':{36:'registerCriticalUserSwitchStakeHolder:',44:'isSharedIPad'},
    'type':{5:'isMultiUserSupported',11:'userType'},'user':{8:'currentUser'}
}
OFFSETS={'launch':[(3,1456),(12,1680),(52,680)],'window':[(47,936),(59,928),(80,952)],
         'backlight':[(112,968)],'service_set':[(1,56)],'screen_set':[(1,976)]}


def inspect(lab,report):
    s=read_source(lab,PINS,'Appearance')
    code,m=s.code,s.method
    did=report['composition']['did'][0]
    code('launch',did+305*4)
    bio=s.named(did+305*4,'SBBiomeAppearanceChangeObserver')
    cap=s.named(did+314*4,'SSScreenCapturer')
    user=s.named(did+350*4,'SBUserSessionController')
    legacy=s.named(did+417*4,'SBLegacyServices')
    s.named(did+474*4,'SBDefaults')
    obs=code('observer',m(bio,'init'))
    opt=s.named(obs+28*4,'BMPublisherOptions')
    code('options',m(opt,'initWithStartDate:endDate:maxEvents:lastN:reversed:'))
    code('configure',m(opt,'initWithStartDate:endDate:indexSearch:maxEvents:lastN:reversed:'))
    start=code('start',m(bio,'_startObserving'))
    for key,sel in [('cancel','invalidate'),('observing','isObserving'),('token','cancellable'),
            ('publisher','appearancePublisher'),('date','lastAppearanceChangeTimestamp'),
            ('setdate','setLastAppearanceChangeTimestamp:')]: code(key,m(bio,sel))
    for site,key,idx,inner in [(27,'completion',23,'finish'),(45,'receive',27,'update')]:
        addr=code(key,s.pair(start+4*site))
        code(inner,s.pair(addr+4*idx))

    init=code('capture',m(cap,'init'))
    for i,key,name in [(17,'snapshot','SSSnapshotter'),(23,'remote','SSDittoRemoteConnection'),
            (29,'supplement','SSApplicationScreenshotSupplementalDataCapturer'),(43,'window','SSScreenshotsWindow')]:
        code(key,m(s.named(init+4*i,name),'init'))
    server=s.named(init+35*4,'SSUIServiceServer')
    window=s.named(init+43*4,'SSScreenshotsWindow')
    code('server',m(server,'initWithDelegate:'))
    for key,owner in [('service',server),('screen',window),('capture',cap)]:
        code(key+'_set',m(owner,'setDelegate:'))
        code(key+'_get',m(owner,'delegate'))
    code('backlight',m(window,'_updateBacklightObservationForWindowScene:'))
    for key,sel in [('recap','startRecap'),('screens','screenshotsWindow'),
            ('current','_currentDisplayLayout'),('bundle','_bundleIDForCurrentApplication')]:
        code(key,m(cap,sel))
    for site,key in [(90,'release'),(114,'layout'),(153,'timeout')]:
        code(key,s.pair(init+site*4))
    for key,sel in [('session','initWithRestartManager:applicationController:'),
            ('bind','_initWithUserManager:restartManager:applicationController:'),
            ('multi','isMultiUserSupported'),('login','isLoginSession'),('type','sessionType'),('user','user')]:
        code(key,m(user,sel))
    check=code('checkin',m(s.ptr(legacy),'checkInPorts'))
    once=code('once',s.target(check+32))
    ports=code('ports',s.ptr(s.pair(once+8)+16))
    code('install',s.target(ports+31*4))
    for site,label in zip((10,39,64),PORTS):
        need(s.string(s.pair(ports+4*site))==label,'Legacy port '+label)
    for key,sites in SELECTORS.items():
        for i,sel in sites.items(): s.selector(s.ranges[key][0]+4*i,sel)
    for key,sites in OFFSETS.items():
        for i,value in sites:
            need(s.u(s.pair(s.ranges[key][0]+4*i,4))==value,f'Appearance offset {key} {i}')
    for key,site,value in [('observer',38,'ApplicationSnapshot'),('layout',30,'<nil>'),
            ('layout',36,'layout received elementCount=%lu firstBundleID=%@'),
            ('timeout',3,'timeout (FrontBoard did not deliver initial layout)')]:
        need(s.string(s.ptr(s.pair(s.ranges[key][0]+4*site)+16))==value,'Appearance literal '+key)
    for owner,size in [(bio,40),(opt,56),(cap,112),(server,64),(window,984),(user,106)]:
        need(s.u(s.ro(owner)+8)==size,'Appearance object size')
    need(s.q(s.ptr(s.pair(s.ranges['window'][0]+36*4,8)))==0x40916c0000000000,'Window level')
    need(s.q(s.pair(init+72*4,8))==0x2020000000,'Capture byref size')
    need(set(PINS)==set(s.ranges),'Appearance inventory')
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['appearance'],'Changed appearance input')
    base=arch=='baseline'
    nop,trap=0xd503201f,0xd4200000
    def add(key,w,calls,refs=None,**groups):
        for name,sites in groups.items():
            for i in sites:
                need(i not in calls,'Repeated call')
                calls[i]=name
        parts['_lab_ap_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})
    def frame(key,end,sign=(),begin=0):
        w=list(b[key])
        if base:
            need(w[begin]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Appearance frame '+key)
            w[begin]=nop
            w[end]=nop if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=nop
        return w
    def ref(name,reg=0,load=None): return ('_lab_ap_'+name,reg,load)
    def stop(w,*spans):
        for a,z in spans: w[a:z]=[trap]*(z-a)
    sel=('_lab_kit_init_sel',8,'add1')
    stack=('_lab_ev_stack',16,16)
    flags=('_lab_ev_block_flags',9,'flags')
    double8=('_lab_ev_block_flags',8,'st_double8')
    lane=('_lab_lang_main',0,0)
    desc=ref('descriptor',8)
    w,calls,refs=parts['_lab_ca_did']
    w=w[:305]+list(b['launch'])+w[305:]
    for start in (323,363,390,420,447):
        stop(w,(start+5,start+20))
        for d,fn in [(0,'st_log'),(1,'identity'),(3,'st_disabled'),(20,'st_ignore'),(26,'ap_trace')]:
            calls[start+d]='_lab_'+fn
    for i,fn in {307:'ap_observer_new',313:'ev_old9',316:'ap_capture_new',322:'ev_old9',
            352:'ap_new',356:'ap_session',362:'ev_old9',419:'ap_checkin'}.items(): calls[i]='_lab_'+fn
    refs.update({305:ref('bio_class'),308:ref('bio_offset',8,'offset'),314:ref('cap_class'),
        317:ref('cap_offset',8,'offset'),350:ref('session_class'),357:ref('user_offset',8,'st_signed21'),
        417:ref('legacy_class')})
    parts['_lab_ca_did']=(w,calls,refs)

    add('observer',frame('observer',60),{13:'ap_super',16:'ap_biome',19:'ap_device',22:'ap_display',
        25:'ap_appearance',30:'ap_new',36:'ap_options',42:'ap_subscribe',46:'ev_old8',53:'ap_start'},
        {7:ref('bio_class',8),10:sel,28:ref('opt_class'),38:ref('use_case',2)},
        identity=[17,20,23,26,43],st_ignore=range(47,52))
    add('options',b['options'],{4:'ap_configure'})
    add('configure',frame('configure',53),{16:'rs_arg27',18:'rs_arg25',20:'ws_arg23',28:'ap_super'},
        {22:ref('opt_class',8),25:sel},ap_nil=[33,36,39],st_ignore=[42,43,44])
    add('start',frame('start',73,(21,29,41,47)),{8:'ap_observing',14:'ap_weak',57:'ap_sink',
        58:'identity',61:'ev_old8'},{17:stack,23:double8,27:ref('completion',16),30:desc,
        37:stack,45:ref('receive',16),48:desc},ap_copy=[35,53],ap_destroy=[63,65,67])
    add('receive',frame('receive',54,(21,29)),{7:'st_x1',10:'st_load',14:'ap_observing',34:'ws_arg19',
        39:'ap_enqueue',41:'ap_observing'},{17:stack,23:flags,27:ref('update',16),30:desc,36:lane},
        st_ignore=[44,47,48])
    add('update',frame('update',20),{8:'ap_timestamp',10:'ap_date_new',11:'identity',15:'ap_setdate',
        24:'st_ignore'},{5:ref('date_class',19)})
    add('completion',frame('completion',42,(17,25)),{6:'st_x1',9:'st_load',29:'ws_arg19',34:'ap_enqueue'},
        {13:stack,19:flags,23:ref('finish',16),26:desc,31:lane},st_ignore=[36,37,38])
    w=frame('finish',29)
    w[30]=trap
    add('finish',w,{8:'ap_error',9:'identity',11:'st_ignore',13:'st_log',14:'identity',17:'st_disabled',
        19:'st_ignore',23:'st_ignore'})
    add('cancel',frame('cancel',13),{6:'ap_invalidate',9:'st_ignore'})
    for key in ('observing','token','date','publisher'): add(key,b[key],{})
    add('setdate',b['setdate'],{2:'ap_store_date'})

    add('capture',frame('capture',195,(84,92,110,116,149,155)),{15:'ap_super',39:'ap_server',
        51:'ap_screen_set',54:'ap_interaction',56:'ap_group',61:'ap_enter',64:'ap_monitor_config',
        68:'st_x8',104:'ap_block',125:'ap_handler',129:'ap_monitor',137:'ap_delay',141:'ap_background',
        159:'ws_arg23',165:'ap_schedule',168:'ap_recap',170:'ws_arg19',183:'ap_dispose'},
        {9:ref('cap_class',8),12:sel,17:ref('snapshot_class'),23:ref('remote_class'),29:ref('supplement_class'),
         35:ref('service_class'),43:ref('window_class'),62:ref('config_class'),72:ref('byref',8,'flags'),
         76:ref('object_class'),80:stack,86:('_lab_ev_block_flags',9,'st_double8'),
         90:ref('release',16),93:desc,106:stack,114:ref('layout',16),117:desc,126:ref('monitor_class'),
         145:stack,153:ref('timeout',16),156:desc},
        ap_new=[19,25,31,37,45,78],ev_old8=[22,28,34,42,48,59,133],ws_arg21=[100],identity=[65,96,120,130,142],
        st_ignore=[166,172,174,175,177,179,180,184,185,186])
    w=frame('snapshot',74)
    stop(w,(17,69))
    add('snapshot',w,{12:'ap_super',15:'ap_off'},{6:ref('snapshot_class',8),9:sel})
    for key in ('remote','supplement'):
        add(key,frame(key,24),{11:'ap_super',15:'ap_endpoint',16:'identity',19:'ev_old8'},
            {5:ref(key+'_class',8),8:sel,13:ref('open_class')})
    add('server',frame('server',40),{12:'ws_arg2',17:'ap_serial',18:'identity',28:'ap_service_super',
        30:'st_ignore',33:'ap_service_set',34:'st_ignore'},
        {7:ref('service_id',8),10:ref('serial_class',21),14:('_lab_lang_main',2,2),
         20:ref('service_class',8),23:ref('identifier_sel',8,'add1')})
    for key in ('service','screen'):
        add(key+'_set',b[key+'_set'],{4:'ap_weak'},{1:ref(key+'_offset',8,'offset')})
        add(key+'_get',frame(key+'_get',8),{6:'st_load',12:'identity'},{3:ref(key+'_offset',8,'offset')})
    add('capture_set',b['capture_set'],{2:'ap_weak'})
    add('capture_get',frame('capture_get',6),{4:'st_load',10:'identity'})
    add('screens',b['screens'],{1:'identity'})


    add('window',frame('window',141,(95,103)),{13:'ap_super',16:'ap_hidden',18:'ap_layer',22:'ap_mask',
        26:'ap_opaque',29:'ap_clear',34:'ap_color',40:'ap_level',43:'ap_controls',46:'ap_new',52:'ev_old8',
        55:'ap_root',58:'ap_new',64:'ev_old8',67:'ap_delegate',69:'ap_begin',73:'ap_attributes',
        79:'ap_queue',85:'ev_old8',88:'ap_weak',109:'ap_copy',112:'ap_watch',114:'ap_purple',120:'ap_debug',
        123:'ap_window_scene',128:'ap_backlight',131:'ap_destroy',133:'ap_destroy'},
        {7:ref('window_class',8),10:sel,27:ref('colors',22,'ap_colors'),36:ref('level_cell',8,8),
         44:ref('root_class'),47:ref('root_offset',8,'offset'),56:ref('orientation_class'),
         59:ref('orientation_offset',8,'offset'),76:ref('queue_name'),80:ref('queue_offset',8,'offset'),
         91:stack,97:('_lab_ev_block_flags',8,'flags'),101:ref('watch_task',16),104:desc},
        identity=[19,30,74,115,124],st_ignore=[23,35,121,129,134])
    w=frame('backlight',125)
    stop(w,(9,112))
    add('backlight',w,{117:'ap_detach',129:'st_ignore'},{112:ref('backlight_offset',8,'offset')})
    w=frame('recap',151)
    stop(w,(10,146))
    add('recap',w,{8:'ap_off'})
    w=frame('layout',54)
    if base: w[46]=0xd63f0120  # blr x9
    add('layout',w,{7:'ws_arg2',9:'ap_elements',12:'ap_first',15:'ap_id',24:'ap_elements',
        29:'hb_count',39:'ap_format',58:'st_ignore'},
        {21:ref('string_class',21),30:ref('missing',8),36:ref('format_string',2)},
        identity=[10,13,16,25,40],st_ignore=[18,19,27,47,48])
    w=list(b['timeout'])
    if base: w[5]=0xd61f0060  # br x3
    add('timeout',w,{},{3:ref('timeout_label',1)})
    w=frame('release',52)
    stop(w,(28,41))
    add('release',w,{7:'st_x1',10:'st_x8',12:'ap_lock',23:'st_log',26:'st_disabled',41:'st_ignore',
        43:'ap_leave',45:'ap_unlock',46:'st_ignore',47:'st_ignore'},
        {19:ref('subsystem'),21:ref('category',1)})
    add('current',b['current'],{1:'ap_get_layout'})
    add('bundle',frame('bundle',37),{5:'ap_current',8:'ap_elements',11:'hb_count',17:'ap_elements',
        21:'ap_at',26:'ap_id',41:'identity'},identity=[6,9,18,22,27],st_ignore=[13,24,29,32])

    add('session',frame('session',30),{9:'ws_arg3',11:'ws_arg19',14:'ap_manager',15:'identity',
        21:'ap_bind'},{7:ref('user_class',21)},st_ignore=[23,24,25])
    w=frame('bind',78)
    for i in (28,29,30): w[i]=(w[i]&~0xffffe0)|((79-i)<<5)
    stop(w,(46,61),(79,80))
    add('bind',w,{13:'ap_arg26',15:'ap_arg24',17:'ws_arg23',25:'ap_super',36:'ap_stakeholder',
        44:'ap_off',61:'st_log',62:'identity',65:'st_disabled'},{19:ref('session_class',8),22:sel},
        st_store=[33,39,42],st_ignore=[67,68,69,70])
    add('multi',b['multi'],{1:'ap_is_multi'})
    add('login',b['login'],{1:'ap_is_login'})
    add('type',frame('type',23),{5:'ap_multi',8:'ap_user',9:'identity',11:'ap_user_type',13:'st_ignore'})
    add('user',frame('user',16),{8:'ap_current_user',9:'identity',12:'ev_old8',20:'identity'})
    add('checkin',frame('checkin',10,begin=5),{8:'ap_once'},{0:ref('once_cell',8,8)})
    add('once',b['once'],{4:'ap_run_once'},{0:ref('once_cell'),2:ref('once_body',1)})
    add('ports',frame('ports',91,(21,48,73)),{},
        {10:ref('port0',1),13:ref('bootstrap_cell',19,19),19:ref('handler0',16),23:ref('table0',20),
         27:ref('binding0'),39:ref('port1',1),46:ref('handler0',16),52:ref('binding1'),
         64:ref('port2',1),71:ref('handler2',16),75:ref('table2',8),79:ref('binding2')},
        ap_receive_right=[18,45,70],ap_install=[31,56,82],ev_old8=[33,35,58,60,84,86])
    add('install',frame('install',17),{12:'ap_copy_empty',21:'ap_copy_empty'})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_APPEARANCE').replace('restore_ranges','appearance_ranges')


def lines():
    return ['LIBKERNEL SB appearance 4 subscriptions, 4 timestamp updates, 2 completions, 2 cancellations',
            'LIBKERNEL SB capture 4 windows, 4 service delegates, 2 layouts first, 2 timeouts first, 4 group leaves',
            'LIBKERNEL SB layout 2 primary IDs, 1 empty, 1 multiple, 4 later callbacks ignored',
            'LIBKERNEL SB sessions 4 stakeholders, 2 single, 1 regular multi, 1 ephemeral multi',
            'LIBKERNEL SB legacy 4 cold and 4 warm checks, 12 local receive rights released']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['appearance']=dict(block.pop('next'),executed=True,publisher='guest')
    block.update(stop=474,capture=dict(owner='SSScreenCapturer',word=314,executed=True,
        backend='local layouts',image_captured=False),session=dict(owner='SBUserSessionController',
        word=350,executed=True),legacy=dict(owner='SBLegacyServices',word=417,executed=True,
        ports=PORTS,scope='guest task'),next=dict(word=474,owner='SBDefaults',selector='localDefaults',executed=False))


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        return bytes([data[0]^1])+data[1:] if (base,n)==(address,size) else data
    s=read_source(lab,PINS,'Appearance')
    ranges=report['appearance']
    checks=[(a,n,'Appearance source '+key) for key,(a,n,_) in ranges.items()]
    for key,sites in SELECTORS.items():
        for i,sel in sites.items():
            stub=s.target(ranges[key][0]+4*i)
            checks.append((s.pair(stub),160,'Appearance selector '+sel))
    for key,sites in OFFSETS.items():
        for i,_ in sites:
            checks.append((s.pair(ranges[key][0]+4*i,4),4,f'Appearance offset {key} {i}'))
    for site,label in zip((10,39,64),PORTS):
        checks.append((s.pair(ranges['ports'][0]+4*site),160,'Legacy port '+label))
    checks.append((s.ptr(s.pair(ranges['window'][0]+36*4,8)),8,'Window level'))
    for address,size,expected in checks:
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc: need(str(exc)==expected,'Unexpected appearance control '+str(exc))
            else: raise AssertionError('Accepted altered input '+expected)
    print('PASS',len(checks),'altered appearance, capture and session inputs rejected')
