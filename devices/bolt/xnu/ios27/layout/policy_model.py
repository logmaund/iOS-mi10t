"""24A446 policy and observer initialization using only in-guest service fixtures."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'launch':(244,'efc7132f064306fd90c4caccd6bb22c901b961b398bc15abd02d195e26d2682f'),
    'policy':(60,'8b38defea01052841cb423046de7fe622a2ce695f0e44e4806dcb45655625658'),
    'educational':(38,'53f43f6cf6e34d5f648e319bdfd8d00c72760548123cf97d4c3c01f3ddf99396'),
    'auth':(192,'04e7e349b3b24e31b98e472bdc661f6af2ef6b35f384777c997cdd5f90a50798'),
    'assertions':(75,'d02bb2cdb59abb53bba62ed4fb2b7ae6afa032534c733c31be08e87791b67e40'),
    'lockout':(60,'5f0438c7cd7e3959d3881d808abad2f2d5deb39bb7490e95a07528fe94287a2b'),
    'display':(34,'d0793ed3de133f8730a6507fd6b38577d386e300a793d9640c7957524a43fd1e'),
    'set_handler':(3,'2a15df8c4ac6c091d1286a0c854043335b2655824c6c4c92e0575a782df6bcdf'),
    'get_handler':(11,'8d751f2ff6d452b4b0ab037cabb9201607ea19ff656fe93ba461be00be77d32f'),
    'secure':(2,'36cc23bb70bc1c1b59cc307e6204dbafdeee922c2168929d194e21890ad85195'),
    'setup':(93,'e62ff54b96a83c886ae5b5ca3e051106272faafb6c953dc12d623852e5734740'),
    'model':(28,'5398c743906087895d1b55c473eb6b7ff97bbb8d55c68c24a001a852854339a1'),
    'mode':(2,'5103ba3de080c52a046485f800433848701faa49ab8f60241a80987ca249d7ac'),
    'sync':(2,'5103ba3de080c52a046485f800433848701faa49ab8f60241a80987ca249d7ac'),
    'cached':(4,'ae78d5f4467fdfb8b6d1a1ded11f2d005fc21d30052f4046ff7dff36fd765bc4'),
    'update':(55,'fe2001496702d3634ebf966fb76ee0c720125719a0bdb5a422bd605964563d03'),
    'cloud':(41,'b32068f1996f2bc219f58daa6cc3e9697325da60382610406142516a46fad43d'),
    'set_update':(3,'2eeb80e63f4930bae52336007b2ea89328bb694430b95149621386e542a25cbb'),
    'set_cloud':(3,'0ecc94a9aebebe56ddab16bf524325fc0adb0b7c2fdb8d1a0ffa066f541cc018'),
    'bag':(2,'f289023bfc90be5c90aa1a98a40c5b356af639e69af0399f5914b2202364955c'),
    'session':(2,'c0b9896d6c3d8aacf384c0d0cf5d897e84f621efe31cc89c980be348eb9c6614'),
    'restart':(2,'6b819324b4a3bc2d390c83c7fe02ea41a1f57ae5d4f2a9b0c9256341a5b8d37f'),
    'get_update':(2,'dfb556a413c8bda5332942d0202e8d5f1e52f45158aec3676294cf11ad5909cb'),
    'get_cloud':(2,'19647f57f48e23c8730ecfc85bdce80bf67ce4eae56e82f97661432fa2018025'),
}

CLASSES={
    680:('SBDefaultAuthenticationPolicy',56),
    694:('SBFUserAuthenticationModelEducationalMode',32),
    700:('SBFUserAuthenticationController',136),
    704:('SBFAuthenticationAssertionManager',32),
    723:('SBFDeviceLockOutController',56),
    740:('SBSecureRenderingViolationHandler',9),
    788:('SBSoftwareUpdatePasscodePolicyManager',33),
    856:('SBiCloudPasscodeRequirementLockoutController',25),
}
SELECTORS={
    'launch':{7:'initWithMobileKeyBag:userSessionController:restartManager:',10:'sessionType',
        18:'initWithKeyBag:',34:'initWithAssertionManager:policy:keybag:model:',
        49:'initWithThermalController:authenticationController:',57:'secureDisplayCoordinator',
        72:'setSecureRenderingViolationHandler:',112:'initWithMobileKeyBag:',
        121:'setSoftwareUpdatePasscodePolicyManager:',180:'initWithMobileKeyBag:',
        189:'setICloudPasscodeRequirementLockoutController:'},
    'educational':{22:'sharedInstance',29:'_refreshStateAndNotify:'},
    'auth':{40:'addObserver:',58:'_setModel:',66:'usesSecureMode',75:'extendedState',78:'lockState',
        85:'hasPasscodeSet',88:'isEffectivelyLocked',96:'date',103:'_setupPolicy:',105:'_scheduleUnblockTimer',
        135:'assertionWithIdentifier:stateDidChangeHandler:'},
    'model':{18:'setDelegate:'},
    'setup':{13:'shouldClearBlockStateOnSync',17:'defaultCenter',49:'addObserverForName:object:queue:usingBlock:',
        69:'addObserver:selector:name:object:',71:'usesSecureMode',74:'isAuthenticatedCached',
        79:'setSecureMode:postNotification:'},
    'display':{28:'setDelegate:'},
    'lockout':{31:'addThermalObserver:',37:'_addPrivateAuthenticationObserver:',47:'_noteLockedOutStateMayHaveChanged:'},
    'update':{23:'weakToStrongObjectsMapTable',33:'defaultCenter',43:'addObserver:selector:name:object:'},
    'cloud':{23:'weakToStrongObjectsMapTable'},
}
OFFSETS={'launch':[(35,696),(50,688),(63,1496),(113,1720),(181,1704)]}
LITERALS=[('auth',42,'HasSEP'),('auth',131,'secureDisplayDeferral'),
          ('assertions',53,'SpringBoard - SBFAuthenticationAssertionManager'),
          ('setup',43,'kSBSyncSessionBegan'),('setup',64,'SBSetupBuddyCompletedNotification')]
NAMES=[('setup',52,'cachePasscode:'),('setup',57,'clearPasscodeCache'),('setup',62,'_uncachePasscodeIfNecessary'),
       ('update',36,'_authRequestCompleted:')]


def inspect(lab,report):
    s=read_source(lab,PINS,'Policy')
    did=report['composition']['did'][0]
    s.code('launch',did+680*4)
    owners={}
    for i,(name,size) in CLASSES.items():
        owners[i]=s.named(did+i*4,name)
        need(s.u(s.ro(owners[i])+8)==size,'Policy size '+name)
    s.named(did+924*4,'SBModalAlertPresentationCoordinator')
    def bind(key,owner,selector):
        return s.code(key,s.method(owner,selector))
    policy,auth=owners[680],owners[700]
    for key,i,site in [('policy',680,7),('educational',694,18),('auth',700,34),
                       ('lockout',723,49),('update',788,112),('cloud',856,180)]:
        bind(key,owners[i],SELECTORS['launch'][site])
    bind('assertions',owners[704],'init')
    for key,name in [('bag','keyBag'),('session','userSessionController'),('restart','restartManager'),
            ('get_update','softwareUpdatePasscodePolicyManager'),('get_cloud','iCloudPasscodeRequirementLockoutController'),
            ('mode','usesSecureMode'),('sync','shouldClearBlockStateOnSync'),
            ('set_update',SELECTORS['launch'][121]),('set_cloud',SELECTORS['launch'][189])]:
        bind(key,policy,name)
    for key,name in [('model','_setModel:'),('setup','_setupPolicy:'),('cached','isAuthenticatedCached'),
                     ('secure','secureDisplayCoordinator')]:
        bind(key,auth,name)
    def site(key,i): return s.ranges[key][0]+4*i
    coord=s.named(site('auth',68),'SBFSecureDisplayCoordinator')
    need(s.u(s.ro(coord)+8)==40,'Policy display size')
    bind('display',coord,'init')
    bind('get_handler',coord,'secureRenderingViolationHandler')
    bind('set_handler',coord,SELECTORS['launch'][72])
    for key,i,name in [('auth',52,'SBFUserAuthenticationModelJournaledDefaults'),('auth',109,'BSCompoundAssertion'),
            ('display',20,'BKSSecureRenderingService'),('setup',15,'NSNotificationCenter'),
            ('assertions',15,'SBFPasscodeLockTrackerForPreventLockAssertions'),
            ('assertions',21,'SBFPasscodeLockTrackerForTransientAssertions')]:
        s.named(site(key,i),name)
    for key,sites in SELECTORS.items():
        for i,sel in sites.items(): s.selector(site(key,i),sel)
    for key,sites in OFFSETS.items():
        for i,value in sites:
            need(s.u(s.pair(site(key,i),4))==value,f'Policy offset {key} {i}')
    for key,i,name in LITERALS:
        need(s.string(s.ptr(s.pair(site(key,i))+16))==name,'Policy literal '+name)
    for key,i,name in NAMES:
        need(s.string(s.pair(site(key,i)))==name,'Policy name '+name)
    for _,_,sel in NAMES[:2]: s.method(policy,sel)
    note=s.ptr(s.ptr(s.pair(site('update',38),8)))
    need(s.string(s.ptr(note+16))=='SBFUserAuthenticationRequestCompletedNotification','Policy update notification')
    for key,i in [('setup',30),('assertions',40),('auth',118)]:
        need(s.q(s.pair(site(key,i),8))==0xc0000000,'Policy block flags')
    need(set(PINS)==set(s.ranges),'Policy inventory')
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['policy'],'Changed policy input')
    trap=0xd4200000
    def ref(name,reg=0,load=None): return ('_lab_gp_'+name,reg,load)
    def add(key,calls,refs=None,end=None,sign=(),unused=(),**groups):
        w=list(b[key])
        for a,z in unused: w[a:z]=[trap]*(z-a)
        for name,sites in groups.items():
            for i in sites:
                need(i not in calls,'Repeated binding '+key)
                calls[i]=name
        if arch=='baseline' and end is not None:
            need(w[0]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Policy frame '+key)
            w[0]=0xd503201f
            w[end]=0xd503201f if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=0xd503201f
        parts['_lab_gp_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})

    w,calls,refs=parts['_lab_ca_did']
    w=w[:680]+list(b['launch'])+w[680:]
    for start in (761,802,829,870,897):
        w[start+5:start+20]=[trap]*15
        for d,fn in [(0,'st_log'),(1,'identity'),(3,'st_disabled'),(20,'st_ignore'),(26,'gp_trace')]:
            calls[start+d]='_lab_'+fn
    for i,fn in {682:'gp_alloc',687:'gp_policy',690:'ap_type',696:'gp_alloc',698:'gp_educational',
            702:'gp_alloc',706:'gp_new',714:'gp_auth',721:'ev_old8',722:'st_ignore',725:'gp_alloc',
            729:'gp_lockout',735:'ev_old9',737:'gp_secure',738:'identity',742:'gp_new',748:'ev_old8',
            752:'gp_set_handler',760:'gp_trace',790:'gp_alloc',792:'gp_update',798:'ev_old8',
            801:'gp_set_update',858:'gp_alloc',860:'gp_cloud',866:'ev_old8',869:'gp_set_cloud'}.items():
        calls[i]='_lab_'+fn
    for i,name in zip(CLASSES,('policy','edu','auth','assert','lock','handler','update','cloud')):
        refs[i]=ref(name+'_class')
    for (i,_),name in zip(OFFSETS['launch'],('auth','lock','handler','update','cloud')):
        refs[i+680]=ref(name+'_offset',8,'offset')
    parts['_lab_ca_did']=(w,calls,refs)

    init=('_lab_kit_init_sel',8,'add1')
    stack=('_lab_ev_stack',16,16)
    flags=('_lab_ev_block_flags',8,'flags')
    desc=ref('descriptor',8)
    for key in ('bag','session','restart','get_update','get_cloud','mode','sync','cached','secure'):
        add(key,{})
    for key in ('set_cloud','set_update'): add(key,{2:'st_store'})
    add('policy',{13:'ws_arg23',15:'ws_arg22',17:'ws_arg20',28:'gp_super'},
        {22:ref('policy_class',8),25:init},50,unused=[(51,60)],st_store=[33,36,39],st_ignore=[40,41,42])
    add('educational',{6:'ws_arg2',14:'gp_super',18:'ws_arg19',22:'pf_shared',23:'identity',
        26:'ev_old8',29:'gp_refresh',31:'st_ignore',32:'st_ignore'},
        {8:ref('edu_class',8),11:init,20:('_lab_pf_bag_class',0,None)},37)
    add('assertions',{12:'gp_super',29:'gp_weak',32:'ws_arg20',52:'gp_copy',57:'gp_record',
        58:'identity',64:'st_ignore'},{6:ref('assert_class',8),9:init,15:ref('prevent_class'),
        21:ref('transient_class'),30:ref('queue',20),34:stack,40:flags,44:ref('diagnostic',16),
        47:desc,53:ref('diagnostic_name',1),62:ref('queue',8)},74,(38,46),
        gp_new=[17,23],ev_old8=[20,26,61],gp_destroy=[66,68])
    add('auth',{15:'rs_arg25',17:'ap_arg24',19:'ap_arg26',21:'ws_arg23',32:'gp_super',
        40:'gp_bag_observer',44:'gp_feature',58:'gp_model',66:'gp_mode',75:'gp_state',78:'gp_state_code',
        85:'gp_configured',88:'gp_locked',96:'gp_date',103:'gp_setup',105:'gp_timer',108:'gp_weak',
        130:'gp_copy',135:'gp_deferral',140:'st_log',144:'st_disabled'},
        {26:ref('auth_class',8),29:init,42:ref('feature_name'),52:ref('journal_class'),68:ref('display_class'),
         94:ref('date_class'),109:ref('compound_class',25),112:stack,118:flags,
         122:ref('changed',16),125:desc,131:ref('deferral_name',2)},182,(116,124),
        unused=[(46,52),(146,164),(183,192)],st_store=[37,61,64],gp_new=[54,70],
        ev_old8=[73,100,139],identity=[76,97,136,141],gp_destroy=[166,168],st_ignore=[164,169,170,171,172,173])
    add('model',{7:'ws_arg20',15:'st_store',18:'gp_delegate',27:'st_ignore'},end=23)
    add('setup',{8:'ws_arg2',11:'st_x8',13:'gp_sync',17:'gp_center',18:'identity',
        22:'gp_weak',42:'gp_copy',49:'gp_subscribe',51:'st_ignore',55:'gp_responds',60:'gp_responds',
        69:'gp_observe',71:'gp_mode',74:'gp_cached',79:'gp_request'},
        {15:ref('center_class'),24:stack,30:flags,34:ref('notification',16),37:desc,43:ref('sync_name',2),
         52:ref('capability0',8,'add1'),57:ref('capability1',8,'add1'),62:ref('setup_sel',8,'add3'),
         64:ref('setup_name',4)},92,(28,36),gp_destroy=[81,83],st_ignore=[84,85,86])
    add('display',{11:'gp_super',16:'gp_new',19:'ev_old8',22:'gp_new',25:'ev_old8',28:'gp_delegate'},
        {5:ref('display_class',8),8:init,14:ref('set_class'),20:ref('service_class')},33)
    add('set_handler',{2:'gp_weak'})
    add('get_handler',{4:'st_load',10:'identity'},end=6)
    add('lockout',{11:'ws_arg23',13:'ws_arg22',22:'gp_super',27:'st_store',31:'gp_observer',
        34:'st_store',37:'gp_observer',40:'ev_old8',43:'ev_old8',47:'gp_note',48:'st_ignore',49:'st_ignore'},
        {16:ref('lock_class',8),19:init},56,unused=[(57,60)])
    add('update',{9:'ws_arg21',17:'gp_super',23:'gp_map',24:'identity',27:'ev_old8',
        30:'st_store',33:'gp_center',34:'identity',43:'gp_observe',44:'st_ignore',45:'st_ignore'},
        {11:ref('update_class',8),14:init,21:ref('map_class'),31:ref('center_class'),
         36:ref('update_sel',8,'add3'),38:ref('note_cell',8,8)},51,unused=[(52,55)])
    add('cloud',{9:'ws_arg19',18:'gp_super',23:'gp_map',24:'identity',27:'ev_old8',30:'st_store',31:'st_ignore'},
        {12:ref('cloud_class',8),15:init,21:ref('map_class')},37,unused=[(38,41)])
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_POLICY').replace('restore_ranges','policy_ranges')


def lines():
    return ['LIBKERNEL SB policy 4 constructors, 4 session and restart links, 3 journal fixtures, 1 educational',
            'LIBKERNEL SB authentication 4 model delegates, 4 sync blocks, 4 setup registrations, 4 timer requests',
            'LIBKERNEL SB display 4 coordinators, 4 weak handlers cleared, 4 local deferrals',
            'LIBKERNEL SB lockout 4 thermal and 4 private observers, 4 initial notifications',
            'LIBKERNEL SB policy links 4 update and 4 cloud managers, 8 distinct maps, 4 completion registrations']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['policy']=dict(block.pop('next'),executed=True,backend='synthetic',live_authentication=False)
    block.update(stop=924,authentication=dict(word=700,slot=696,executed=True),
        lockout=dict(word=723,slot=688,executed=True),render_handler=dict(word=740,slot=1496,executed=True),
        update_policy=dict(word=788,slot=1720,executed=True),cloud_policy=dict(word=856,slot=1704,executed=True),
        next=dict(word=924,owner='SBModalAlertPresentationCoordinator',
                  selector='initWithSceneDeactivationManager:',executed=False))



def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        return bytes([data[0]^1])+data[1:] if (base,n)==(address,size) else data
    s=read_source(lab,PINS,'Policy')
    ranges=report['policy']
    checks=[(a,n,'Policy source '+key) for key,(a,n,_) in ranges.items()]
    for key,sites in SELECTORS.items():
        for i,sel in sites.items():
            stub=s.target(ranges[key][0]+4*i)
            checks.append((s.pair(stub),160,'Policy selector '+sel))
    for key,sites in OFFSETS.items():
        for i,_ in sites:
            checks.append((s.pair(ranges[key][0]+4*i,4),4,f'Policy offset {key} {i}'))
    for key,i,name in LITERALS:
        addr=s.pair(ranges[key][0]+4*i)
        checks.append((s.ptr(addr+16),160,'Policy literal '+name))
    for key,i,name in NAMES:
        checks.append((s.pair(ranges[key][0]+4*i),160,'Policy name '+name))
    note=s.ptr(s.ptr(s.pair(ranges['update'][0]+38*4,8)))
    checks.append((s.ptr(note+16),160,'Policy update notification'))
    unique={}
    for address,size,expected in checks:
        unique.setdefault((address,size),expected)
    for (address,size),expected in unique.items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc: need(str(exc)==expected,'Unexpected policy control '+str(exc))
            else: raise AssertionError('Accepted altered input '+expected)
    print('PASS',len(unique),'altered policy inputs rejected')
