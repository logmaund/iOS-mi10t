"""24A446 modal presenter, alert queues and startup deferral."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'launch':(255,'b7d6665ed33ee34600cbab30567cafd75c1a376470feb339432e54ae393e2319'),
    'coordinator':(87,'cc800924f8cf93fbe77168f4a9fe5c98d0c254aead4e6b72ddf3beaa6d377cf8'),
    'system':(11,'c2ad7892c35c3c84d78abfdbc8050cd39ba88f9d875dcc3f4d256ed865380596'),
    'configure':(48,'4e3f58f82a9f2b0635fc16db66cc48e363ac9c98aa6c9464b483d901a6d5d8fb'),
    'items':(240,'a4d0e0de788ab9ed77a5c62ba9e1a31d71d2e3a25de1e39ef34d35faf5fae430'),
    'queue':(25,'6db2bdc5cda581f610ac3121304e0f03371280a512dd482d5e25bf83908b3cca'),
    'hold':(54,'68f3c31fc2ef03b0cb9a187ee6b64b946a6e7a470415827ccfb631cc8cca3254'),
    'transition':(49,'f7eacc2cc84451077510cbbec3e05772696a54a3917b3c65d5d01270414b2c10'),
    'deliver':(17,'af3630ff9ced2bf4f6acd19d83465f83fd8ba01d8bcdfe9a40ac744c750f2e58'),
    'scene':(5,'d64b21bb72fec87cfab520edbbf8d122593ce0271d610b11b7d0a18c314eb83c'),
    'session':(5,'28ad89c5f5900da726bc30050d60c4524cc9f4eebc96563c2fbdf5c09d6d9c50'),
    'get_items':(5,'22858bdabe1effedd59b75ff98f002de65338dd23fc56b9e18ad1031de332fac'),
    'deactivation':(2,'d598436bff3a9dd6f386d52e9d196b4b622d920d9df2d4b374773cddd2c4c4b8'),
    'delegate':(11,'f801bbebab6a2d971aa29d20e0ed1e041cf7ac6de89c21320c601cbdb8c91939'),
    'set_delegate':(3,'5c8b0364cc879c0002c8d8efbe250a2497621b78c48a9a94b8f05b1cefe501ea'),
    'presenter':(2,'f289023bfc90be5c90aa1a98a40c5b356af639e69af0399f5914b2202364955c'),
    'set_presenter':(3,'df5e44ffc002beb7d2516283d9dc1a11e0d7f0e5585883127f1f055221784875'),
    'showing':(2,'f57ec809096a88a565edc2c3a5f8036fb456dd24c4c26c7c8db0e5d448442945'),
    'allowed':(7,'2a308cfbf6c168265f0240b001cb735c5f7068e55c04bfdda0116541eddf6eb7'),
    'visible':(14,'3653c8da35c7c1bfd903585998b4e7f699944a9bb05a3726d0a1136ecb69aa30'),
    'foreground':(21,'0c674546ae24ab34df8e598a3043419538efba5ca0ae29253ffa41a043e9a87e'),
    'get_system':(2,'509d712a0d747485a74d3684f00fd4941c9c210d3f084bf792b1b75c5e6c3652'),
    'set_system':(3,'f619f748fab37a5b40f12936c4da78dbd3de45993ccf9d277932599959e0f92f'),
    'activate':(15,'e8a85b3310766faf59a546793a09dbee4bf3c80d28712bc9daf63baafa554364'),
    'append':(25,'1df3a2362c43cecccb59505b73dc4c5f28425ba44eac391bdf16acc95ad43779'),
    'prepend':(26,'50cf836c70a776a58c1341c9303e062caeb82e3e2c85e6fb70c31b3f435f2e8e'),
    'drain':(23,'74c9c27c96e59b1559f320a76290d314eab6ad7f836811cc3a1be92153cbd598'),
    'contains':(2,'aab04c4a6d8f33fac8d8e633f0f4041bbdcf7a0f8ec57d67bf81745b72e7b6e3'),
    'remove':(28,'47084ea110bc0dbf23b2d9825bbbc5c12cd059b8e23f90a76e0da58cba143bb9'),
    'has':(9,'6a3da757175b6a85189de99d2699bfac6d8576d8187ed497e778b4af04cf2c17'),
}

SELECTORS={
    'launch':{7:'sceneManager',10:'sceneDeactivationManager',15:'initWithSceneDeactivationManager:',
              27:'initForSystemApplication',57:'setDelegate:',60:'_setSpringBoardPresenter:',
              125:'userSessionController',134:'initWithUserSessionController:restartManager:applicationController:',
              144:'alertItemsController',148:'_setSystemModalAlertPresenter:',204:'setForceAlertsToPend:forReason:'},
    'system':{5:'_initWithModalAlertPresentationCoordinator:scene:'},
    'configure':{25:'weakObjectsHashTable',38:'addObserver:'},
    'items':{81:'defaultCenter',**{i:'addObserver:selector:name:object:' for i in (91,100,110,118,126)},
             129:'localDefaults',132:'miscellaneousDefaults',135:'suppressAlertsForKeynote',
             179:'configurationForDefaultMainDisplayMonitor',202:'setTransitionHandler:',206:'monitorWithConfiguration:'},
    'visible':{8:'count'},'showing':{1:'isShowingModalAlert'},'allowed':{3:'isShowingSystemModalAlert'},
    'hold':{21:'addObject:',26:'count',30:'removeObject:',33:'count',36:'activatePendedAlertsIfNecessary'},
    'activate':{14:'_processAlertItemQueuesAnimated:'},'deliver':{8:'_processAlertItemQueuesAnimated:'},
    'has':{4:'count'},'append':{12:'addObject:'},'prepend':{13:'insertObject:atIndex:'},
    'drain':{6:'copy',9:'removeAllObjects',11:'array'},'contains':{1:'containsObject:'},
    'remove':{11:'containsObject:',15:'removeObject:'},
}
OFFSETS={'launch':[(16,784),(28,776),(135,2136)],'scene':[(0,1440)],'session':[(0,680)],'get_items':[(0,2136)]}
NOTES=[(84,86,'_buddyDidExit','SBSetupBuddyCompletedNotification'),
       (92,94,'_activeCallStateDidChange:','SBActiveCallStateChangedNotification'),
       (101,103,'_silencingHardwareButtonPressed:','SBLockButtonPressedNotification'),
       (101,111,'_silencingHardwareButtonPressed:','SBActionButtonPressedNotification'),
       (101,119,'_silencingHardwareButtonPressed:','SBVolumeButtonPressedNotification')]
LITERALS=[('coordinator',61,'SpringBoard - SBModalAlertPresentationCoordinator'),
          ('items',165,'SpringBoard - SBAlertItemsController'),('launch',200,'StartupTransition')]


def note_address(s,base,i):
    if i==86: obj=s.ptr(s.pair(base+4*i))
    else: obj=s.ptr(s.ptr(s.pair(base+4*i,8)))
    return s.ptr(obj+16)


def inspect(lab,report):
    s=read_source(lab,PINS,'Alerts')
    did=report['composition']['did'][0]
    s.code('launch',did+924*4)
    app=s.named(report['uikit']['extra'][0],'SpringBoard')
    manager=s.named(did+254*4,'SBSceneManager')
    modal=s.named(did+924*4,'SBModalAlertPresentationCoordinator')
    pres=s.named(did+948*4,'SBModalAlertPresenter')
    controller=s.named(did+1044*4,'SBAlertItemsController')
    s.named(did+1179*4,'SBUserNotificationCenter')
    items=s.code('items',s.method(controller,SELECTORS['launch'][134]))
    queue=s.named(items+41*4,'SBAlertItemsObjectQueue')
    for owner,size in [(modal,72),(pres,48),(controller,184),(queue,16)]:
        need(s.u(s.ro(owner)+8)==size,'Alert class size')
    for owner,methods in [
            (app,dict(scene='sceneManager',session='userSessionController',get_items='alertItemsController')),
            (manager,dict(deactivation='sceneDeactivationManager')),
            (modal,dict(coordinator='initWithSceneDeactivationManager:',delegate='delegate',set_delegate='setDelegate:',
                presenter='_getSpringBoardPresenter',set_presenter='_setSpringBoardPresenter:',
                showing='isShowingSystemModalAlert',allowed='canShowApplicationModalAlerts')),
            (pres,dict(system='initForSystemApplication',configure=SELECTORS['system'][5],
                visible='isShowingModalAlert',foreground='isForeground')),
            (controller,dict(hold='setForceAlertsToPend:forReason:',activate='activatePendedAlertsIfNecessary',
                get_system='_systemModalAlertPresenter',set_system='_setSystemModalAlertPresenter:')),
            (queue,dict(queue='init',has='hasObject',contains='containsObject:',append='appendObject:',
                prepend='prependObject:',remove='removeObject:',drain='dequeueAllObjects'))]:
        for key,sel in methods.items(): s.code(key,s.method(owner,sel))
    transition=s.code('transition',s.pair(items+191*4))
    s.code('deliver',s.pair(transition+27*4))
    def site(key,i): return s.ranges[key][0]+4*i
    for i,name in [(52,'NSMutableOrderedSet'),(63,'NSMutableSet'),(79,'NSNotificationCenter'),
                   (127,'SBDefaults'),(177,'FBSDisplayLayoutMonitorConfiguration'),(203,'FBSDisplayLayoutMonitor')]:
        s.named(items+4*i,name)
    for key,sites in SELECTORS.items():
        for i,sel in sites.items(): s.selector(site(key,i),sel)
    for key,sites in OFFSETS.items():
        for i,value in sites:
            need(s.u(s.pair(site(key,i),4))==value,f'Alerts offset {key} {i}')
    for i,j,sel,note in NOTES:
        need(s.string(s.pair(items+4*i))==sel,'Alert observer '+sel)
        need(s.string(note_address(s,items,j))==note,'Alert notification '+note)
    for key,i,name in LITERALS:
        need(s.string(s.ptr(s.pair(site(key,i))+16))==name,'Alert literal '+name)
    for key,i in [('coordinator',48),('items',152),('transition',23)]:
        need(s.q(s.pair(site(key,i),8))==0xc0000000,'Alert block flags')
    need(set(PINS)==set(s.ranges),'Alert inventory')
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['alerts'],'Changed alerts input')
    trap=0xd4200000
    def ref(name,reg=0,load=None): return ('_lab_ma_'+name,reg,load)
    def add(key,calls,refs=None,end=None,begin=0,sign=(),unused=(),**groups):
        w=list(b[key])
        for a,z in unused: w[a:z]=[trap]*(z-a)
        for name,sites in groups.items():
            for i in sites:
                need(i not in calls,'Repeated binding '+key)
                calls[i]=name
        if arch=='baseline' and end is not None:
            need(w[begin]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Alerts frame '+key)
            w[begin]=0xd503201f
            w[end]=0xd503201f if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=0xd503201f
        parts['_lab_ma_'+key]=(w,{i:fn if fn.startswith('_') else '_lab_'+fn for i,fn in calls.items()},refs or {})

    w,calls,refs=parts['_lab_ca_did']
    w=w[:924]+list(b['launch'])+w[924:]
    for start,skip,stop,release,trace in [(985,990,1005,1007,1015),(1016,1024,1037,1037,1043),
            (1073,1078,1091,1091,1097),(1098,1104,1117,1117,1123),(1129,1134,1147,1147,1153),
            (1154,1159,1172,1172,1178)]:
        w[skip:stop]=[trap]*(stop-skip)
        for i,fn in [(start,'st_log'),(start+1,'identity'),(start+3,'st_disabled'),
                     (release,'st_ignore'),(trace,'ma_trace')]: calls[i]='_lab_'+fn
    w[964:978]=[trap]*14
    for i,fn in {926:'ma_alloc',931:'ma_scene',932:'identity',934:'ma_deactivation',935:'identity',
            939:'ma_coordinator',945:'ev_old9',946:'st_ignore',947:'st_ignore',950:'ma_alloc',951:'ma_system',
            957:'ev_old9',958:'st_log',959:'identity',962:'st_disabled',978:'st_ignore',
            981:'ma_set_delegate',984:'ma_set_presenter',1046:'ma_alloc',1049:'ma_session',1050:'identity',
            1058:'ma_items',1065:'ev_old9',1066:'st_ignore',1068:'ma_get_items',1069:'identity',
            1072:'ma_set_system',1128:'ma_hold'}.items(): calls[i]='_lab_'+fn
    refs.update({924:ref('modal_class'),928:('_lab_ev_app',8,None),940:ref('modal_offset',8,'ca_offset20'),
        948:ref('pres_class'),952:ref('pres_offset',8,'rs_signed24'),1044:ref('items_class'),
        1059:ref('items_offset',8,'offset'),1124:ref('startup',3)})
    parts['_lab_ca_did']=(w,calls,refs)
    init=('_lab_kit_init_sel',8,'add1')
    stack=('_lab_ev_stack',16,16)
    flags=('_lab_ev_block_flags',8,'flags')
    desc=ref('descriptor',8)
    for key,sym in [('scene','_lab_rs_scene_offset'),('session','_lab_ap_user_offset'),
                    ('get_items','_lab_ma_items_offset')]:
        add(key,{},{0:(sym,8,'offset')})
    for key in ('deactivation','presenter','get_system'): add(key,{})
    for key in ('set_system','set_presenter'): add(key,{2:'st_store'})
    add('delegate',{4:'st_load',10:'identity'},end=6)
    add('set_delegate',{2:'ma_weak'})
    add('coordinator',{9:'ws_arg21',17:'ma_super',34:'st_store',37:'ma_weak',40:'ws_arg21',
        60:'ma_copy',65:'ma_record',66:'identity',72:'st_ignore',77:'st_ignore'},
        {11:ref('modal_class',8),14:init,21:ref('set_cell',22,'factories'),38:ref('lane',21),
         42:stack,48:flags,52:ref('diagnostic',16),55:desc,61:ref('modal_name',1),70:ref('lane',8)},
        83,sign=(46,54),unused=[(84,87)],ma_set=[23,28],ev_old8=[26,31,69],ma_destroy=[74,76])
    add('system',{5:'ma_configure'},end=10)
    add('configure',{10:'ws_arg22',12:'ws_arg20',20:'ma_super',25:'ma_hash',26:'identity',29:'ev_old8',
        32:'ma_nil',35:'ma_nil',38:'ma_no_scene',39:'st_ignore',40:'st_ignore'},
        {14:ref('pres_class',8),17:init,23:ref('hash_class')},47)
    add('foreground',{},end=19,begin=6,unused=[(7,19)])
    add('visible',{8:'ma_count'},end=12,begin=4)
    add('showing',{1:'ma_visible'})
    add('allowed',{3:'ma_showing'},end=6)

    add('items',{14:'ap_arg26',16:'ap_arg24',18:'ws_arg23',26:'ma_super',81:'ma_center',
        129:'ma_local',130:'_objc_claimAutoreleasedReturnValue',132:'send_misc',
        133:'_objc_claimAutoreleasedReturnValue',135:'ma_suppress',137:'pf_drop25',138:'ma_end_local',
        141:'ma_weak',144:'ap_arg24',169:'ma_record',179:'ma_config',202:'ma_install',206:'ma_monitor'},
        {20:ref('items_class',8),23:init,41:ref('queue_cell',23,'factories'),52:ref('order_cell',23,'factories'),
         63:ref('set_cell',23,'ma_sets'),79:ref('center_class'),84:ref('buddy_sel',8,'add3'),
         86:ref('note0',8),92:ref('call_sel',8,'add3'),94:ref('cell1',8,8),101:ref('button_sel',24),
         103:ref('cell2',8,8),111:ref('cell3',8,8),119:ref('cell4',8,8),127:('_lab_defaults_class',8,0),
         142:ref('lane',24),146:stack,152:('_lab_ev_block_flags',8,'st_double8'),156:ref('diagnostic',16),
         159:desc,165:ref('items_name',1),174:ref('lane',8),177:ref('config_class'),
         183:stack,191:ref('transition',16),194:desc,203:ref('monitor_class')},
        230,sign=(150,158,187,193),unused=[(231,240)],st_store=[34,37,40],ma_new_queue=[43,48],
        ma_order=[54,59],ma_set=[65,70,75],ev_old8=[46,51,57,62,68,73,78,173,210],
        identity=[82,170,180,207],ma_observe=[91,100,110,118,126],ma_copy=[164,199],
        ma_destroy=[212,215,217],st_ignore=[176,213,218,219,220,221])
    add('transition',{10:'st_x1',12:'ws_arg20',14:'ws_arg21',35:'ma_copy',37:'ma_enqueue',39:'ma_destroy'},
        {17:stack,23:flags,27:ref('deliver',16),30:desc},48,sign=(21,29),st_ignore=[40,41,42])
    add('deliver',{5:'st_load',8:'ma_process',16:'st_ignore'},end=12)
    add('hold',{8:'ws_arg3',11:'st_log',12:'identity',15:'st_disabled',18:'st_ignore',21:'ma_add',
        24:'st_ignore',26:'ma_count',30:'ma_erase',33:'ma_count',36:'ma_activate',37:'st_ignore'},
        end=41,unused=[(42,54)])
    add('activate',{5:'ma_check_lane',14:'ma_process'},end=10)
    add('queue',{11:'ma_super',16:'ma_order',19:'ev_old8'},{5:ref('queue_class',8),8:init,14:ref('order_class')},24)
    add('has',{4:'ma_count'},end=8)
    add('append',{7:'ws_arg2',12:'ma_add',21:'st_ignore'},end=17,unused=[(22,25)])
    add('prepend',{7:'ws_arg2',13:'ma_insert',22:'st_ignore'},end=18,unused=[(23,26)])
    add('contains',{1:'ma_contains_item'})
    add('remove',{7:'ws_arg2',11:'ma_contains',15:'ma_erase',24:'st_ignore'},end=20,unused=[(25,28)])
    add('drain',{6:'ma_snapshot',9:'ma_clear',11:'ma_array',12:'identity',14:'st_ignore',22:'identity'},end=18)
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_ALERTS').replace('restore_ranges','alerts_ranges')


def lines():
    return ['LIBKERNEL SB modal 4 system presenters, 4 deactivation links, 4 delegate round trips',
            'LIBKERNEL SB alerts 8 queues, 20 notification registrations, 2 suppression flags set',
            'LIBKERNEL SB alert hold 4 startup reasons, 4 duplicate holds, 4 final releases',
            'LIBKERNEL SB alert queues 4 ordered drains, 4 independent second queues, 4 empty drains',
            'LIBKERNEL SB alert layout 8 copied transitions, 4 main queue deliveries, 4 expired owners ignored']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['modal']=dict(block.pop('next'),executed=True,slot=784,presenter_slot=776,rendered=False)
    block.update(stop=1179,alert_items=dict(word=1044,slot=2136,executed=True,notifications=[r[3] for r in NOTES]),
        alert_hold=dict(word=1128,reason='StartupTransition',executed=True,release='guest exercise'),
        next=dict(word=1179,owner='SBUserNotificationCenter',selector='initWithApplicationController:',executed=False))



def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        return bytes([data[0]^1])+data[1:] if (base,n)==(address,size) else data
    s=read_source(lab,PINS,'Alerts')
    ranges=report['alerts']
    checks=[(a,n,'Alerts source '+key) for key,(a,n,_) in ranges.items()]
    for key,sites in SELECTORS.items():
        for i,sel in sites.items():
            stub=s.target(ranges[key][0]+4*i)
            checks.append((s.pair(stub),160,'Alerts selector '+sel))
    for key,sites in OFFSETS.items():
        for i,_ in sites:
            checks.append((s.pair(ranges[key][0]+4*i,4),4,f'Alerts offset {key} {i}'))
    for key,i,name in LITERALS:
        addr=s.pair(ranges[key][0]+4*i)
        checks.append((s.ptr(addr+16),160,'Alert literal '+name))
    base=ranges['items'][0]
    for i,j,sel,note in NOTES:
        checks.append((s.pair(base+4*i),160,'Alert observer '+sel))
        checks.append((note_address(s,base,j),160,'Alert notification '+note))
    unique={}
    for address,size,expected in checks:
        unique.setdefault((address,size),expected)
    for (address,size),expected in unique.items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc: need(str(exc)==expected,'Unexpected alerts control '+str(exc))
            else: raise AssertionError('Accepted altered input '+expected)
    print('PASS',len(unique),'altered alerts inputs rejected')
