"""Relocate application setup, singleton, event registration and the bounded event pump."""
from inventory import audit
from entry_model import resolve, export
from frameworks import need
from startup_source import read_source
import restore_model

PINS={
    'setup':(84,'56587c9b76f8f810a19a73755e8887ee2e4df19a623128efb99d1f76d076ee84'),
    'slow':(6,'5fd904b43d7b42f59143d8b585becbb1ec134aebc276048d5eca91d6bfd8aef6'),
    'configure':(3,'5b951db0f9485987747daa3e51cf750e472c1e074b8f22590f16940984d3780c'),
    'qos':(5,'7651279a205c73b14049f94bc3d4be5ed6bf04e5a6fb0c87eda975b96cce610b'),
    'system':(2,'5103ba3de080c52a046485f800433848701faa49ab8f60241a80987ca249d7ac'),
    'reg':(3,'3f861f1f70dd635aa26e43b244e0deddbf5cd2bec121921c87677805386115d5'),
    'push':(24,'c9fb6d4b7a32a73869643c8d64100a0ac5276977e85e2163a456cf55bf652c51'),
    'single':(50,'3fc9306ef7d442e6b9a00a091b16c4d62750a226d97b60c9a81f846e0263277d'),
    'shared':(3,'dcd150ec36956268de2489ab6177a958ffd6c37ba9b19c73f84cc1266b418a72'),
    'init':(136,'433c72824678c4ef3960618b90e4aa4700b7eb9e1e42ac7ec9d0b3d63b6758a9'),
    'run':(154,'b022ea4daa4d9d1ff10f9dfafea0bd811ec24ef4508b3f50eedfa4eb60af5769'),
    'implicit':(2,'5103ba3de080c52a046485f800433848701faa49ab8f60241a80987ca249d7ac'),
    'service':(2,'2f6110664dbd16b514a0c2c7c8326932a36e85d2f15b91e57ca76efd2c7a625a'),
    'gs':(50,'a7057c73d1c389ca85fb94ac6bfb27c7aa17ffb6df9dc3651606a4f70612f084'),
    'callback':(107,'2b3e5b56b93a31747cf082b0c7b7472b730014197e2c1ae6f3c68fe81b4b047d'),
    'stamp':(2,'dc0647a8f63aacbe9d6b7a7bf9b54950de74e29f82066e71731415b61d501071'),
    'route':(3,'2081af6d20e02a4da5f27427e1d42235a695218197cd2f6dcc7eb57146a54563'),
}

FIELDS={50:792,60:544,69:1096,78:1296,86:536,90:872,97:760}
NOTIFICATIONS=['UserDefaultsChanges','SignificantTimeChangeNotification','LanguageChangedNotification',
               'LocaleWillChangeNotification','LocaleChangedNotification','AlertItemStateChangeNotification',
               'KeyBagLockStatusNotification','NameLayerTreeNotification','BackgroundRefreshStatusChangedNotification',
               'HangTracerEnabledStateChangedNotification','KeyboardLayoutChangedNotification']


def inspect(lab,report):
    s=read_source(lab,PINS,'Events')
    code,ptr,pair,method=s.code,s.ptr,s.pair,s.method
    def follow(pc): return resolve(s.cache,pc,s.u(pc))
    def name(cls): return s.string(ptr(s.ro(cls)+24))
    def meta(cls,sel): return method(ptr(cls),sel)
    def field(pc,offset): need(s.u(pair(pc,4))==offset,'Event ivar offset')
    setup=report['uikit']['setup'][0]
    sb=s.named(report['uikit']['extra'][0],'SpringBoard')
    shell=ptr(sb+8)
    app=ptr(shell+8)
    need(name(shell)=='UISystemShellApplication' and name(app)=='UIApplication' and
         s.u(s.ro(sb)+8)==2384,'SpringBoard layout')
    code('setup',setup+175*4)
    slow=code('slow',setup+393*4)
    need(pair(slow)==pair(setup+210*4)+254 and s.target(slow+20)==setup+216*4,'Event once path')
    for i,owner in [(183,'UIEventFetcher'),(238,'_UISceneEventResponder'),(244,'_UIAfterCACommitQueue')]:
        need(name(pair(setup+i*4))==owner,'Event owner '+owner)
    s.named(setup+230*4,'NSMutableArray')
    block=code('configure',pair(setup+197*4))
    s.selector(block+8,'_configureEventFetchingWorkloop:')
    code('qos',meta(app,'_configureEventFetchingWorkloop:'))
    code('system',meta(shell,'registerAsSystemApp'))
    for i,sel in [(209,'registerAsSystemApp'),(229,'_startStatusBarServerIfNecessary')]:
        s.selector(setup+4*i,sel)
    code('reg',follow(setup+179*4))
    push=code('push',follow(setup+227*4))
    single=code('single',follow(setup+251*4))
    s.selector(single+27*4,'init')
    shared=code('shared',meta(app,'sharedApplication'))
    init=code('init',method(sb,'init'))
    for i,owner in [(38,'SpringBoard'),(47,'SBDeviceOrientationUpdateManager'),(56,'NSHashTable'),
                    (75,'SBHearingTestModeCoordinator'),(94,'SBSynchronizeCloudCriticalDataOperation')]:
        s.named(init+i*4,owner)
    for i,offset in FIELDS.items(): field(init+i*4,offset)
    field(setup+254*4,152)
    run=code('run',method(app,'_run'))
    for i,offset in [(56,224),(61,176),(88,160)]: field(run+i*4,offset)
    for j,what in enumerate(NOTIFICATIONS): s.selector(run+(33+j*2)*4,'_registerFor'+what)
    for i,sel in [(23,'_accessibilityInit'),(82,'registerAsSystemApp'),
                  (99,'disablesFrontBoardImplicitWindowScenes'),(112,'_isSystemUIService')]:
        s.selector(run+i*4,sel)
    code('implicit',method(sb,'disablesFrontBoardImplicitWindowScenes'))
    code('service',meta(app,'_isSystemUIService'))
    s.named(run+126*4,'_UISceneLifecycleMultiplexer')
    for i in (50,73): s.named(single+i*4,'NSAssertionHandler')
    gs=code('gs',follow(run+153*4))
    cb=code('callback',pair(setup+175*4))
    s.named(cb+16*4,'CATransaction')
    code('stamp',follow(cb+24*4))
    code('route',follow(cb+30*4))
    for i,sel in [(62,'_event'),(66,'_setGSEvent:'),(76,'isIgnoringInteractionEvents'),
                  (80,'_isInteractionEvent:'),(92,'sendEvent:'),(96,'finishFrameWithToken:')]:
        s.selector(cb+i*4,sel)
    need(s.string(pair(cb+67*4))=='Touch' and pair(cb+67*4)==pair(cb+82*4),'Touch log category')
    cells=[pair(pc,8) for pc in (single+17*4,shared,setup+252*4,run+21*4,report['uikit']['ui'][0]+81*4)]
    need(len(set(cells))==1 and pair(push+5*4,8)==pair(gs+11*4)+24,'Shared application and mode stack')
    cf='/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'
    gs_lib='/System/Library/PrivateFrameworks/GraphicsServices.framework/GraphicsServices'
    need(ptr(pair(setup+224*4,8))==export(s.cache,cf,'_kCFRunLoopDefaultMode') and
         gs==export(s.cache,gs_lib,'_GSEventRun') and follow(gs+31*4)==export(s.cache,cf,'_CFRunLoopRunInMode') and
         ptr(pair(follow(setup+258*4)))==export(s.cache,'/usr/lib/libobjc.A.dylib','_objc_storeStrong'),
         'Event startup imports')
    need(s.q(pair(gs+12*4,8))==0x422d63c622000000 and set(PINS)==set(s.ranges),'Event loop inputs')
    return s.ranges,s.words

def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['events'],'Changed Events inputs')
    base=arch=='baseline'
    nop=0xd503201f
    def frame(k,ret,start=0,end=None,pac=0):
        w=list(b[k][start:end])
        if base:
            need(w[pac]==0xd503237f and w[ret] in (0xd65f0fff,0xd50323ff),'Events frame '+k)
            w[pac]=nop
            w[ret]=nop if w[ret]==0xd50323ff else 0xd65f03c0
        return w
    def add(name,words,calls,refs=None):
        parts['_lab_'+name]=(words,{i:v if v.startswith('_') else '_lab_'+v for i,v in calls.items()},refs or {})
    trap=0xd4200000
    def bind(calls,**groups):
        for fn,indices in groups.items():
            for i in indices: calls[i]='_lab_ev_'+fn

    # Reuse the validated first half and both original dispatch_once paths.
    first,calls,refs=parts['_lab_kit_setup']
    original_once=len(first)-6
    calls.pop(original_once+4)
    del refs[original_once],refs[original_once+2]
    w=[*first[:175],*b['setup']]
    if base:
        for i in (177,191,199): w[i]=nop
    # The local flags record aligns the once token at +8 instead of +254.
    w[213]=0xf9400508
    w[219:221]=[trap]*2
    bind(calls,register=[179],prepare=[182],alloc_fetcher=[185],fetch=[205],get_class=[208],
         system=[209],event_init=[223],push=[227],status=[229],collection=[232,240,246],
         old8=[237,243,249],singleton=[251],store=[258])
    refs.update({175:('_lab_ev_callback',16,None),180:('_lab_ev_storage',0,None),
                 183:('_lab_ev_fetcher',0,None),187:('_lab_ev_stack',16,16),193:('_lab_ev_block_flags',9,'flags'),
                 197:('_lab_ev_block',16,None),200:('_lab_ev_descriptor',8,None),210:('_lab_ev_flags',8,None),
                 216:('_lab_ev_extension',8,'search_flags'),221:('_lab_ev_flags',8,'read_byte'),
                 224:('_lab_ev_mode_ref',8,8),230:('_lab_ev_array',8,0),233:('_lab_ev_collections',25,None),
                 238:('_lab_ev_responder',0,None),244:('_lab_ev_commit',0,None),252:('_lab_ev_app',27,8),
                 254:('_lab_ev_fetch_offset',9,'offset')})
    # Stop setup before FBSWorkspace. Check its inputs and return to the
    # UIApplicationMain caller using the previous workload's frame restore.
    w.extend(first[175:original_once])
    for i,destination,slow,fn,token,block in [
            (27,28,first[original_once:],'kit_once','kit_token','kit_once_block'),
            (215,216,b['slow'],'ev_once','ev_flags','ev_once_block')]:
        pos=len(w)
        w[i]=0x54000001|((pos-i)<<5)
        w.extend(slow)
        w[-1]=0x14000000|((destination-pos-5)&0x3ffffff)
        calls[pos+4]='_lab_'+fn
        refs[pos]=('_lab_'+token,0,None)
        refs[pos+2]=('_lab_'+block,1,None)
    parts['_lab_kit_setup']=(w,calls,refs)
    ui,calls,refs=parts['_lab_uikit']
    # The UIKit prefix has already been verified in the preceding mode.
    from uikit_model import inspect as kit_inputs
    _,kit=kit_inputs(lab,report)
    ui[79:81]=[*kit['ui'][79:84],0x94000000]
    bind(calls,pop=[80],run=[83],finish=[84])
    refs[81]=('_lab_ev_app',8,0)
    for key in ('system','implicit','service','stamp','route'):
        add('ev_'+key,b[key],{})
    add('ev_register',b['reg'],{},{0:('_lab_ev_handler',8,'store_arg64')})
    add('ev_block',b['configure'],{2:'ev_configure'})
    add('ev_configure',b['qos'],{4:'ev_qos'})
    add('ev_shared',b['shared'],{2:'identity'},{0:('_lab_ev_app',8,0)})
    add('ev_push',frame('push',19),{11:'ev_create',14:'ev_append',23:'ev_stop_prior'},
        {5:('_lab_ev_modes',20,'ev_modes'),8:('_lab_ev_callbacks',2,2),15:('_lab_ev_prior',8,0)})

    # Both singleton assertion paths fail closed, including a replacement
    # object returned from init. Repeated reads use +sharedApplication.
    w=frame('single',45)
    w.extend([trap]*24)
    add('ev_singleton',w,{16:'ev_trace',21:'ev_alloc',24:'ev_old8',26:'ev_hold8',
        27:'ev_init',38:'ev_trace',49:'ev_release'},{17:('_lab_ev_app',23,'ev_app')})
    w=frame('init',135)
    for i in (15,110): w[i:i+13]=[trap]*13
    refs={38:('_lab_fb_class',8,8),41:('_lab_kit_init_sel',8,'add1'),47:('_lab_ev_orientation',8,0),
          56:('_lab_ev_hash',21,'ev_hash'),75:('_lab_ev_hearing',8,0),94:('_lab_ev_sync',8,0)}
    refs.update({i:(f'_lab_ev_field{i}',8,'offset') for i in FIELDS})
    add('ev_init',w,{10:'fb_log',11:'identity',13:'fb_disabled',30:'fb_end21',37:'ev_trace',44:'ev_super',
        49:'ev_component',55:'ev_old9',58:'ev_component',59:'identity',65:'ev_old9',67:'ev_component',
        68:'identity',74:'ev_old9',77:'ev_component',83:'ev_old9',85:'ev_portrait',96:'ev_component',
        102:'ev_old8',104:'ev_start_sync',105:'fb_log',106:'identity',108:'fb_disabled',123:'fb_end21',
        129:'ev_trace'},refs)

    w=frame('run',149)
    for i,j in [(85,88),(101,108),(117,119),(123,126)]: w[i:j]=[trap]*(j-i)
    calls={9:'_objc_autoreleasePoolPush',17:'ev_trace',23:'ev_access',30:'ev_trace',31:'ev_begin',
           60:'ev_multi',72:'ev_lock',81:'ev_class',82:'ev_system',94:'ev_scene8',97:'ev_scene_drop',
           99:'ev_implicit',111:'ev_class',112:'ev_service',115:'ev_class',119:'ev_plugin',
           128:'ev_mux',129:'identity',131:'ev_delay',133:'ev_mux21',136:'ev_complete',
           138:'_objc_autoreleasePoolPop',144:'ev_trace',153:'ev_loop'}
    for j in range(len(NOTIFICATIONS)): calls[33+2*j]='ev_note'+str(j)
    add('ev_run',w,calls,{18:('_lab_ev_accessing',22,'ev_access'),21:('_lab_ev_app',8,0),
        54:('_lab_ev_observing',8,'ev_observe'),56:('_lab_ev_config_offset',8,'offset'),
        61:('_lab_ev_bits_offset',8,'offset'),83:('_lab_ev_launch',22,'ev_launch'),
        88:('_lab_ev_scene_offset',8,'offset'),126:('_lab_ev_mux_owner',8,0)})

    # GSEventRun normally never returns. Keep the real mode lookup and
    # back edge, exiting through the saved epilogue on a guest stop result.
    w=frame('gs',49,pac=2)
    w[10]=nop
    w[15:17]=[trap]*2
    w[32]=0x35000000|((44-32)<<5)
    w[34:44]=[trap]*10
    add('ev_loop',w,{19:'ev_count',24:'ev_count',27:'ev_at',31:'ev_pump'},
        {11:('_lab_ev_modes',22,'ev_array'),12:('_lab_ev_interval',8,'flags8')})
    w=frame('callback',106)
    w[33:61]=[trap]*28
    for i in (74,89): w[i]=0x54000000|(((33-i)&0x7ffff)<<5)
    add('ev_callback',w,{10:'_objc_autoreleasePoolPush',12:'ev_clock',14:'ev_budget',20:'ev_frame',
        24:'ev_stamp',25:'ev_time',28:'ev_input',30:'ev_route',62:'ev_event',63:'identity',66:'ev_set',
        71:'ev_debug',76:'ev_ignore',80:'ev_interaction',86:'ev_debug',92:'ev_send',93:'ev_drop22',
        96:'ev_frame_end',98:'_objc_autoreleasePoolPop'},
        {16:('_lab_ev_transaction',24,'ev_tx'),31:('_lab_ev_app',25,'ev_current'),
         67:('_lab_ev_touch',0,None),69:('_lab_ev_log1',1,None),
         82:('_lab_ev_touch',0,None),84:('_lab_ev_log2',1,None)})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_EVENTS').replace('restore_ranges','event_ranges')


def lines():
    return ['LIBKERNEL SB events 4 SpringBoard instances, 4 init calls, 8 shared reads, 4 releases',
            'LIBKERNEL SB events 4 workloops, 44 observer requests, 4 default modes, 4 bounded stops',
            'LIBKERNEL SB events 8 timers, 4 user signals, 12 callbacks, 8 sent, 4 ignored, 12 frames closed']


def continuation(cache,entry,result):
    def follow(pc): return resolve(cache,pc,audit.u32(cache.read(pc,4),0))
    setup=follow(follow(entry+1321*4)+78*4)
    need(follow(setup+265*4)==export(cache,'/usr/lib/system/libsystem_kernel.dylib','_kdebug_trace'),
         'Event setup continuation')
    ui=result['uikit']
    ui.update(setup_stop=259,run=True,run_mode='bounded guest event sources',workspace=False)
    for site in ui['later_sites']:
        site['executed']=site['word'] in (223,227,251)
        if site['word']==223: site['adapter']='guest'
    result['event_registration']=result.pop('next_call')
    result['event_registration']['executed']=True
    result['application']=dict(owner='SpringBoard',size=2384,initializer='relocated with guest super and services',
                               notifications=NOTIFICATIONS,display=False,callback='local events only')
    result['next_call']=dict(scope='setup',word=265,symbol='_kdebug_trace',executed=False)


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        if (base,n)!=(address,size): return data
        return bytes([data[0]^1])+data[1:]
    for key,(address,size,_) in report['events'].items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Events source '+key,'Unexpected Events control failure '+str(exc))
            else: raise AssertionError('Accepted changed Events input '+key)
    print('PASS',len(report['events']),'altered Events ranges rejected')
    # These data words live outside the pinned instruction ranges. Changing
    # any one must fail before the guest is built, even with identical code.
    s=read_source(lab,PINS,'Events')
    setup=report['uikit']['setup'][0]
    cases=[(s.ro(s.named(report['uikit']['extra'][0],'SpringBoard'))+8,4,'SpringBoard layout'),
           (s.pair(report['events']['gs'][0]+12*4,8),8,'Event loop inputs'),
           (s.pair(setup+224*4,8),8,'Event startup imports')]
    for owner,offsets in [('init',FIELDS),('run',(56,61,88)),('setup',(254,))]:
        pc=setup if owner=='setup' else report['events'][owner][0]
        cases.extend((s.pair(pc+i*4,4),4,'Event ivar offset') for i in offsets)
    for address,size,expected in cases:
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)==expected,'Unexpected event metadata failure '+str(exc))
            else: raise AssertionError('Accepted changed event data '+hex(address))
    print('PASS',len(cases),'altered application and loop metadata fields rejected')
