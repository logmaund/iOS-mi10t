"""Button routing, icon visibility and common SpringBoard startup in 24A446."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'controller':(47,'99a181c61b9c65e2c7bc6e6613f1c4005ff3bc5b86c59f2abf918dc37cc19269'),
    'launch':(109,'2a36cb1f817f56b98ffd22047dda104683d2598092e365cf76fdec05cc477402'),
    'button':(19,'8518d0fd74cb833e6a2c6bca6d6cfcaa3d64ca6d75bdcd2afd637fc4d053982c'),
    'bind':(60,'d50c8462b01f11914edbc8e2a82169cb204f0caa6b1675effaf1ef61af0aa623'),
    'get':(2,'989bb1a041c93e09fa2954014eaba1a46b19128664c6bbb210694e0989f09532'),
    'set':(3,'c875919164bf871ce5716fa92fa0d9be814972e9a96419c4b14b553c791e0401'),
    'map':(40,'629576cc15206a1cca2e2443d1067c2d2d060839338c83dda431319ede635d04'),
    'registrations':(2,'e02b24857a70a599c3a86de45585ed3ccba998bc5b78880c003c0bee29e78c1d'),
    'consumers':(19,'5f4bd839c98d3dab524e6ed3cf8526920aaf5d1d70075154b0506458f46ac261'),
    'send':(2,'a393443e434721e49ffa53cf16d4209aec55ba0db668bf26628c0c124a767e9b'),
    'route':(319,'c0bd57903f5dbb7ad6739693432fa5ebd8af8945306c0575671d23218b9ae432'),
    'notify':(29,'b718bfa67863b36b3a7180e4ccc60dc2926164fa7bbb56c06314964876455829'),
    'background':(47,'53264f6a3e3e7afc6327a7dc3cda3bd589ba7dd0a778cbe596c5b7075464069f'),
    'work':(95,'3008ab9d87eed9d537c429d1bbe84824647a17b32d22bbeb9789bf3ba0f5d751'),
    'deliver':(18,'66f53e7014849f0b20e57759c842fe1d4f9950151228bab211b1810a6ceb5a18'),
    'note':(3,'0317b3dce87975c8151dfa7a0f31c37fb701731cc216cc517f6e06acb73d13ff'),
    'hidden':(98,'aa9df4eccc0be39ef605d5bc9a32bdf9ee1b3705a72cdeaa0bfd6c6e0048c308'),
    'load':(369,'eb3fe08e3df1a7ba2b426faaa183e601b13e88d07a8b19cfd7b8cfb819258420'),
    'pre':(1,'110f46b5b35c069160560c6ad6786f647dd44e8760a52a46fc22dbbcd7630b91'),
    'ids':(78,'dd5d29ae1e3e301aba48acde34a1862f079c1196033afd4d97b0d5c10c8c8610'),
    'common':(207,'612c766e182ca575da01c1936d713ddaaaf894ded6659264598808591bc48860'),
    'date':(21,'3fafe73c33cd888ff1442448bb4200cc67677f1090327046978714509745361b'),
    'make_date':(15,'750ccd21cb5c793faa55709039b419372ee93d16b472f594db3b9db3586f6b25'),
    'logger':(165,'503f66863a6198bb46cd39cf47d734ea89680a817f4e574ffa4733a45bd0236e'),
    'layout':(39,'5eda244a9ac5a2eca2242ae770cc05a5945a338d4d1b1ee2c3dbc77073f1dd10'),
    'press0':(4,'c8a59e010257730051dd05a5e203bcb4405b3830c206f275cbae0d253a9b8b6c'),
    'press1':(4,'8bce06953f3d67e3002790be54430e01531f0ba11a481028f83bf18e92b4ba62'),
    'press2':(4,'b04b4ce8bad4a0077657357d4bc30a3e8d847845a92b77d5ee3f1d58965dda45'),
    'press3':(4,'f79489d2b6c6ee6c1882a928967e5f2b4fdcdda03cb542b2d98ac173ca6fe6c0'),
}

ICON='com.apple.springboard.appIconVisibilityPreferencesChanged'
BUTTONS=['HomeButton','LockButton','VolumeIncreaseButton','VolumeDecreaseButton']


def inspect(lab,report):
    s=read_source(lab,PINS,'Buttons')
    code,m=s.code,s.method
    init=report['controller']['controller'][0]
    did=report['composition']['did'][0]
    code('controller',init+224*4)
    code('launch',did+101*4)
    app=s.named(did+56*4,'SBApplicationController')
    btn=s.named(did+101*4,'SBHardwareButtonService')
    for key,sel in [('button','init'),('bind','_initWithSystemServiceServer:'),('get','applicationController'),
            ('set','setApplicationController:'),('map','_mutableRegistrationsForButtonKind:createIfNecessary:'),
            ('registrations','_registrationsForButtonKind:'),('consumers','hasConsumersForHomeButtonSinglePress'),
            ('send','_sendEvent:buttonKind:withPriority:'),('route','_sendEvent:buttonKind:withPriority:continuation:')]:
        code(key,m(btn,sel))
    for i,kind in enumerate(BUTTONS):
        addr=code('press'+str(i),m(btn,'consume'+kind+'SinglePressUpWithPriority:'))
        s.selector(addr+12,'_sendEvent:buttonKind:withPriority:')
    need(s.string(s.ptr(s.pair(init+225*4)+16))==ICON,'Icon notification')
    code('notify',s.pair(init+227*4))
    bg=code('background',m(app,'_updateVisibilityOverridesInBackground'))
    work=code('work',s.pair(bg+28*4))
    code('deliver',s.pair(work+69*4))
    restriction=s.named(init+31*4,'SBApplicationRestrictionController')
    code('note',m(restriction,'noteVisibilityOverridesDidChange'))
    for key,sel in [('hidden','bundleIdentifiersWithVisibilityOverrideHidden'),('load','_loadApplications:remove:'),
                    ('pre','_preLoadApplications'),('ids','_appInfosToBundleIDs:')]:
        code(key,m(app,sel))
    code('common',s.target(did+137*4))
    date=s.named(did+165*4,'BSDateTimeCache')
    shared=code('date',m(s.ptr(date),'sharedInstance'))
    code('make_date',s.ptr(s.pair(shared+60)+16))
    logger=s.named(did+170*4,'SBSensitiveUILogger')
    code('logger',m(logger,'init'))
    layout=s.named(did+201*4,'SBDisplayLayoutPublisherCoordinator')
    code('layout',m(layout,'init'))
    for key,site,sel in [('button',12,'_initWithSystemServiceServer:'),('bind',49,'setHardwareButtonDelegate:'),
        ('route',19,'_registrationsForButtonKind:'),('route',90,'eventPriority'),('route',118,'canReceiveEvents'),
        ('route',151,'eventMask'),('route',233,'_sendXPCMessageForEvent:buttonKind:priority:toClient:'),
        ('controller',19,'allInstalledApplications'),('controller',25,'_loadApplications:remove:'),
        ('load',204,'_loadApplicationFromApplicationInfo:informVisibilityOverridesDidChange:'),
        ('load',340,'_sendInstalledAppsDidChangeNotification:removed:replaced:updated:'),
        ('notify',24,'_updateVisibilityOverridesInBackground'),('work',41,'update'),
        ('deliver',17,'noteVisibilityOverridesDidChange'),('hidden',55,'isCurrentlyVisible'),
        ('common',23,'lastExitContext'),('layout',29,'sharedInstance')]:
        s.selector(s.ranges[key][0]+4*site,sel)
    for i,n in [(104,2368),(173,1488),(204,2376)]:
        need(s.u(s.pair(did+4*i,4))==n,'Startup ivar '+str(i))
    for owner,size in [(btn,96),(layout,48),(logger,40),(date,81)]:
        need(s.u(s.ro(owner)+8)==size,'Startup object size')
    need(s.string(s.pair(init+263*4))=='_memoryWarningReceived','Memory warning selector')
    need(s.string(s.pair(did+118*4))=='SB_STARTUP_COMMON_INIT','Common launch signpost')
    s.named(init+283*4,'SBFMobileKeyBag')
    s.named(did+210*4,'SBRestartManagerWorkspaceDataSource')
    need(set(PINS)==set(s.ranges),'Buttons inventory')
    return s.ranges,s.words

def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['buttons'],'Changed Buttons input')
    base=arch=='baseline'
    nop,trap=0xd503201f,0xd4200000
    def add(key,w,calls,refs=None):
        parts['_lab_hb_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})
    def frame(key,end,sign=(),begin=0):
        w=list(b[key])
        if base:
            need(w[begin]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Buttons frame '+key)
            w[begin]=nop
            w[end]=nop if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=nop
        return w
    def ref(name,reg=0,load=None): return ('_lab_hb_'+name,reg,load)
    guard=('_lab_guard_cell',8,8)
    guard9=('_lab_guard_cell',9,9)
    sel=('_lab_kit_init_sel',8,'add1')
    stack=('_lab_ev_stack',16,16)
    def redirect(w,idx,target):
        w[idx]=(w[idx]&~0xffffe0)|((target-idx)<<5)
    def wire(w,calls,indices,fn):
        for i in indices: calls[i]='_lab_'+fn
    def block(w,*spans):
        for a,z in spans: w[a:z]=[trap]*(z-a)
    def groups(pairs,**more):
        out=dict(pairs)
        for name,sites in more.items():
            for i in sites: out[i]=name
        return out
    # Extend both caller prefixes without moving their existing branch destinations.
    w,calls,refs=parts['_lab_st_controller']
    w=w[:224]+list(b['controller'])+w[224:]
    for i in (13,23,177,186): redirect(w,i,len(w)-1)
    if base: w[229]=nop
    for fn,sites in dict(hb_center=[224],hb_watch=[234],hb_trace=[241,257],hb_installed=[243],
                         identity=[244,261],hb_load=[249],st_ignore=[250],hb_default=[260],hb_memory=[270]).items():
        wire(w,calls,sites,fn)
    refs.update({225:ref('icon',3),227:ref('notify',16),258:ref('center_class'),263:ref('warning',3),
                 265:ref('memory_cell',8)})
    parts['_lab_st_controller']=(w,calls,refs)
    w,calls,refs=parts['_lab_ca_did']
    w=w[:101]+list(b['launch'])+w[101:]
    block(w,(115,130),(143,158),(183,201))
    for fn,sites in dict(hb_new=[103,172,203],ev_old9=[109,178,209],st_log=[110,138],identity=[111,139],
                         st_disabled=[113,141],st_ignore=[130,158,169],hb_trace=[136,164],hb_common=[137],
                         hb_date=[167],hb_demo=[181]).items():
        wire(w,calls,sites,fn)
    refs.update({101:ref('button_class'),104:ref('button_offset',8,'offset'),165:ref('date_class'),
        170:ref('logger_class'),173:ref('logger_offset',8,'offset'),179:ref('ui_class'),
        201:ref('layout_class'),204:ref('layout_offset',8,'offset')})
    parts['_lab_ca_did']=(w,calls,refs)

    add('button',frame('button',18),{7:'hb_server',8:'identity',12:'hb_bind',14:'st_ignore'},
        {5:ref('server_class')})
    add('bind',frame('bind',59),{8:'ws_arg19',16:'hb_super',21:'hb_alloc',25:'hb_auth',28:'ev_old8',
        30:'hb_alloc',34:'hb_auth',37:'ev_old8',39:'hb_alloc',43:'hb_auth',46:'ev_old8',
        49:'hb_delegate',52:'st_store',53:'st_ignore'},{10:ref('button_class',8),13:sel,19:ref('auth_class',22,'hb_auth'),
        22:ref('policy0',8),31:ref('policy1',8),40:ref('policy2',8)})
    add('get',b['get'],{})
    add('set',b['set'],{2:'st_store'})
    add('consumers',frame('consumers',18),{6:'hb_mask_for',7:'identity',9:'hb_value',11:'st_ignore'})
    add('map',frame('map',35),{9:'hb_map_get',10:'identity',17:'hb_alloc',23:'hb_alloc',26:'ev_old8',
        30:'hb_map_set',39:'identity'},{15:ref('list_class'),21:ref('map_class')})
    add('registrations',b['registrations'],{1:'hb_map'})
    for i in range(4):
        key='press'+str(i)
        add(key,b[key],{3:'hb_send'})
    add('send',b['send'],{1:'hb_route'})
    # No continuation and no diagnostic logging. The original loop decides
    # priority, eligibility, event-mask selection and the first matching client.
    w=frame('route',317)
    block(w,(28,49),(100,117),(130,149),(163,173),(181,193),(213,227),(236,298))
    w[82]=w[318]=trap
    add('route',w,groups({19:'hb_registrations',53:'ws_arg19',58:'hb_enum',86:'hb_client',
        90:'hb_priority',118:'hb_can',121:'hb_endpoint',151:'hb_mask',202:'hb_enum',233:'hb_send_local'},
        st_log=[22,94,124,156,175,207],identity=[20,23,87,95,122,125,157,176,208],
        st_disabled=[26,98,128,160,179,211],st_ignore=[49,149,173,193,194,227,298,299,301,302]),
        {14:guard,69:ref('zero',8,'flags'),73:ref('zero',8,'flags'),304:guard9})

    w=frame('notify',28)
    block(w,(12,22))
    add('notify',w,{6:'st_log',7:'identity',10:'st_disabled',22:'st_ignore',24:'hb_background'})
    flags=('_lab_ev_block_flags',9,'flags')
    add('background',frame('background',46,(20,30)),{8:'hb_snapshot',12:'hb_queue',13:'identity',
        33:'ws_arg20',37:'hb_enqueue',38:'st_ignore',40:'st_ignore',41:'st_ignore'},
        {16:stack,22:flags,26:ref('descriptor',9),28:ref('work',16)})
    w=frame('work',93,(61,71))
    w[34]=w[94]=trap
    add('work',w,{17:'st_x8',22:'hb_enum',38:'hb_rule',39:'identity',41:'hb_update',43:'st_ignore',
        51:'hb_enum',54:'st_ignore',78:'hb_enqueue',80:'st_ignore'},
        {9:guard,57:stack,63:flags,67:ref('descriptor',9),69:ref('deliver',16),
         75:('_lab_lang_main',0,0),82:guard9})
    add('deliver',frame('deliver',13),{8:'hb_old9',17:'hb_note'})
    add('note',b['note'],{1:'hb_changed'})
    w=frame('hidden',92)
    w[45]=w[97]=trap
    add('hidden',w,{19:'hb_count',22:'hb_capacity',23:'identity',29:'st_x8',34:'hb_enum',
        50:'hb_rule',51:'identity',55:'hb_visible',59:'hb_append',60:'st_ignore',68:'hb_enum',
        71:'st_ignore',73:'hb_copy',76:'ev_old8',77:'st_ignore',96:'identity'},
        {10:guard,16:ref('set_class',20),80:guard9})

    # Initial load only. No removals or failed per-record loads in the fixture.
    add('pre',b['pre'],{})
    w=frame('load',367)
    block(w,(102,116),(127,161),(222,223),(256,272),(282,308))
    w[57]=w[196]=w[368]=trap
    add('load',w,groups({15:'ws_arg2',17:'ws_arg19',20:'hb_pre',25:'hb_array',28:'hb_remove',
        36:'hb_array',41:'ws_arg21',66:'hb_existing',76:'hb_remove',79:'hb_append',94:'hb_count',
        96:'st_log',100:'st_disabled',120:'ws_arg19',167:'hb_array',170:'hb_union',174:'ws_arg19',
        199:'hb_push',204:'hb_record',223:'st_x8',236:'hb_format',246:'hb_step',276:'hb_pop',
        340:'hb_summary',342:'hb_restrictions'},hb_alloc=[23,30,33,165],hb_enum=[46,89,125,179,312],
        dp_bundle=[61,228,250],hb_ids=[320,326,332],identity=[62,67,97,205,229,237,251,321,327,333],
        st_ignore=[70,71,81,92,116,163,247,248,272,273,274,316,343,344,345,346,347,348,349,351,353]),
        {11:guard,21:ref('set_types',24,'hb_sets'),185:ref('zero',8,'flags'),216:ref('added',8),
         218:ref('replaced',9),225:ref('transaction_class',25),231:ref('string_class'),
         234:ref('format_string',2),355:guard9})
    w=frame('ids',72)
    w[37]=w[77]=trap
    add('ids',w,{12:'ws_arg2',16:'hb_alloc',21:'ws_arg20',26:'hb_enum',40:'dp_bundle',41:'identity',
        45:'hb_append',46:'st_ignore',54:'hb_enum',57:'st_ignore',58:'st_ignore',76:'identity'},
        {8:guard,14:ref('set_class'),60:guard9})

    # Common initialization with a warm once token and no signal exit.
    w=frame('common',199)
    block(w,(45,55),(56,69),(73,184),(200,207))
    add('common',w,{13:'hb_common_begin',20:'hb_current',21:'identity',23:'hb_last',24:'identity',
        26:'st_ignore',28:'hb_type',31:'hb_status',32:'identity',35:'hb_type',37:'st_log',
        38:'identity',41:'st_disabled',69:'st_ignore',71:'hb_signal',184:'st_ignore',185:'st_ignore'},
        {9:guard,14:ref('warm',8,8),18:ref('process_class'),187:guard9})
    add('date',frame('date',19,begin=10),{9:'identity',17:'hb_once'},
        {0:ref('token',8,8),4:ref('cache',8,0),13:ref('token'),15:ref('make_date',1)})
    add('make_date',frame('make_date',10),{5:'hb_alloc',14:'hb_publish'},
        {3:ref('date_class'),6:ref('cache',8,'replace')})
    w=frame('logger',164)
    block(w,(13,155))
    add('logger',w,{11:'hb_logging',156:'st_ignore'},{9:ref('feature')})
    add('layout',frame('layout',38),{11:'hb_super',16:'hb_set_new',17:'identity',20:'ev_old8',
        22:'hb_set_new',23:'identity',26:'ev_old8',29:'hb_publisher',30:'identity',33:'ev_old8'},
        {5:ref('layout_class',8),8:sel,14:ref('set_types',20,'hb_layout'),27:ref('publisher_class')})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def lines():
    return ['LIBKERNEL SB buttons 4 delegates, 16 kinds tested, 16 delivered, 16 empty, 16 unmatched',
            'LIBKERNEL SB installed 4 added, 4 replaced, 4 system exclusions, 4 change summaries',
            'LIBKERNEL SB visibility 12 workers, 4 unchanged, 8 main deliveries, 4 unrelated ignored',
            'LIBKERNEL SB common 2 empty exits, 2 normal exits, 4 date caches, 4 layout coordinators']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['hardware_buttons']=dict(block.pop('next'),executed=True)
    block['icon_visibility']=dict(block.pop('controller_next'),executed=True,queue='guest dispatch')
    block.update(stop=210,controller_stop=271,buttons=BUTTONS,clients='local fixtures',
        next=dict(word=210,owner='SBRestartManagerWorkspaceDataSource',executed=False),
        controller_next=dict(word=271,operation='deferred snapshot migration checks',executed=False))


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_BUTTONS').replace('restore_ranges','buttons_ranges')


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        if (base,n)!=(address,size): return data
        return bytes([data[0]^1])+data[1:]
    for key,(address,size,_) in report['buttons'].items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Buttons source '+key,'Unexpected Buttons control failure '+str(exc))
            else: raise AssertionError('Accepted changed Buttons input '+key)
    print('PASS',len(report['buttons']),'altered Buttons ranges rejected')

    # The name, selector targets, and ivar cells are outside the pinned text.
    s=read_source(lab,PINS,'Buttons')
    init=report['controller']['controller'][0]
    did=report['composition']['did'][0]
    checks=[(s.pair(did+4*i,4),4,'Startup ivar '+str(i)) for i in (104,173,204)]
    checks.extend([(s.ptr(s.pair(init+225*4)+16),160,'Icon notification'),
                   (s.pair(init+263*4),160,'Memory warning selector'),
                   (s.pair(did+118*4),160,'Common launch signpost')])
    for key,site,selector in [('route',90,'eventPriority'),('route',118,'canReceiveEvents'),
            ('route',151,'eventMask'),('work',41,'update'),('hidden',55,'isCurrentlyVisible'),
            ('deliver',17,'noteVisibilityOverridesDidChange')]:
        stub=s.target(report['buttons'][key][0]+4*site)
        checks.append((s.pair(stub),160,'Buttons selector '+selector))
    for address,size,expected in checks:
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)==expected,'Unexpected Buttons metadata failure '+str(exc))
            else: raise AssertionError('Accepted modified Buttons metadata '+expected)
    print('PASS',len(checks),'altered button and visibility metadata fields rejected')
