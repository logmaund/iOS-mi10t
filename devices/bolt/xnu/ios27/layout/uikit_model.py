"""Relocate the 24A446 shell options, early service calls and UIKit class lookup."""
from inventory import audit
from entry_model import resolve, export
import hashlib
from frameworks import need
from startup_source import read_source
import restore_model

PINS={
    'main':(1337,'1decf0d8424df1d6216b817b4187adf96abf1bf269fa89795d5c164d2cceee45'),
    'cfg':(35,'ee3fa687436089ba65d32d66e64ae02dffe07d973a82ef28bb05e2e23f0ea3bd'),
    'extra':(3,'96a6744421bf16b9e41756c7cf9f5c3e389d6d330fc64ccee034af0235025af2'),
    'services':(107,'c338a9c03586d43b192edbcab21cd6c7d28ed529224ec80c4165c480ce161e6c'),
    'init':(20,'5a9e90dd82a9731fc56ea30227f1863d1bd89a54004939bd7cbf6b7fd7eef9ac'),
    'dark':(2,'7c722d0adc58fd2495f06c5c1a8c7ae6106de38c95fe87ced7c9233c7a7229aa'),
    'sleep':(2,'c06b5c5bf88a75a6f32affbc5c3a512a12b8ea01d1dcad3157d6d4ab7381dc71'),
    'watch':(16,'cb0c2516bc5dcb45b74b500630bba4e78354d756bf76a8a2cc616045869c6240'),
    'register':(16,'b31f4c27bbbd9c529deea33dd0a6f7f198283ca9e532d3c4a68944ebc7454beb'),
    'getdark':(2,'0d049bbd8baf2fa4412ad7db4e86b940f447d9585f6db68116e97c7c9e49605e'),
    'getsleep':(2,'80dc0f62399e7c0a705722d8957c0b6a29001e1bbdba0a106fa2aaa5b16ac878'),
    'getwatch':(2,'dfb556a413c8bda5332942d0202e8d5f1e52f45158aec3676294cf11ad5909cb'),
    'getregister':(2,'f289023bfc90be5c90aa1a98a40c5b356af639e69af0399f5914b2202364955c'),
    'ui':(84,'49b4703fe4856888775000e98de88e0fa3336f9033dd08f52a7b17e65d53caa5'),
    'setup':(175,'b5586512c24ae6355d8ea9a001826c0d751d51452ff09cfd28e7a0425c21601e'),
    'once':(6,'34d065d0ed51526d3eee8c9e75d10ea85652bcf288cbe4eb6bcf6fb55953c69c'),
}

SERVICES={10:'SBApplicationServer',43:'SBFMobileKeyBag',73:'SBBiometricsService',
          88:'SBSoftwareUpdateService',93:'SBApplicationStateServiceSingleton',
          96:'SBApplicationSupportServiceSingleton',99:'CCSControlCenterServicesManager'}
LOADERS=['_UIApplicationConfigurationLoader','_UIScreenInitialDisplayConfigurationLoader',
         '_UIDeviceInitialDeviceConfigurationLoader']
LITERALS=dict(app_name='SpringBoard',watchdog='com.apple.springboard.oswatchdog',
              power='powerexperienced',timer='ReducedIdleTimer',prewarm='ActivePrewarm',init_sel='init')


def inspect(lab,report):
    s=read_source(lab,PINS,'UIKit')
    code,ptr,pair,method=s.code,s.ptr,s.pair,s.method
    def follow(pc): return resolve(s.cache,pc,s.u(pc))
    def name(cls): return s.string(ptr(s.ro(cls)+24))
    main=code('main',report['sb_entry']['entry'])
    cfg=code('cfg',ptr(pair(main+1284*4)+16))
    extra=code('extra',ptr(pair(cfg+23*4)+16))
    sb=s.named(extra,'SpringBoard')
    sel='initializeSystemServicesBeforeApplicationDidFinishLaunching'
    s.selector(extra+8,sel)
    svc=code('services',method(ptr(sb),sel))
    for i,owner in SERVICES.items():
        s.named(svc+i*4,owner)
        s.selector(svc+(i+2)*4,'sharedInstance' if i<93 else 'startService' if i<99 else 'startServices')
    for i,selector in [(79,'beforeApplicationDidFinishLaunchingDependencies'),(82,'idleTimerService'),
                       (85,'registerServices')]:
        s.selector(svc+4*i,selector)
    opt=s.named(follow(main+1286*4)+65*4,'FBMutableSystemShellInitializationOptions')
    parent=ptr(opt+8)
    need(name(parent)=='FBSystemShellInitializationOptions','FrontBoard options parent')
    init=code('init',method(parent,'init'))
    for i,key,getter in [(7,'dark','resetDarkBootState'),(18,'sleep','systemSleepInterval'),
                         (22,'watch','independentWatchdogPortName'),(26,'register','registerAdditionalServicesBlock')]:
        setter='set'+getter[0].upper()+getter[1:]+':'
        s.selector(cfg+i*4,setter)
        code(key,method(opt,setter))
        code('get'+key,method(parent,getter))
    ui=code('ui',follow(main+1321*4))
    setup=code('setup',follow(ui+78*4))
    once=code('once',setup+387*4)
    need(pair(setup+23*4,8)==pair(once) and s.target(once+20)==setup+28*4,'UIKit once token')
    for j,selector in enumerate(('startPreloadInitializationContext','_startPreloadInitialDisplayContext',
                                 '_startPreloadInitialDeviceContext')):
        pc=setup+(94+7*j)*4
        need(name(pair(pc))==LOADERS[j],'UIKit loader class')
        s.selector(pc+8,'sharedLoader')
        s.selector(pc+20,selector)
    s.selector(setup+137*4,'length')
    s.selector(ui+83*4,'_run')
    literal=dict(app_name=ptr(pair(main+1316*4)+16),watchdog=ptr(pair(cfg+19*4)+16),
                 power=pair(cfg+8*4),timer=pair(cfg+10*4),prewarm=pair(ui+14*4),init_sel=pair(init+7*4))
    need({k:s.string(v) for k,v in literal.items()}==LITERALS,'UIKit configuration literals')
    need(set(s.ranges)==set(PINS),'UIKit input coverage')
    return s.ranges,s.words

def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['uikit'],'Changed UIKit inputs')
    base=arch=='baseline'
    nop=0xd503201f
    def frame(k,ret,start=0,end=None,pac=0):
        w=list(b[k][start:end])
        if base:
            need(w[pac]==0xd503237f and w[ret] in (0xd65f0fff,0xd50323ff),'UIKit frame '+k)
            w[pac]=nop
            w[ret]=nop if w[ret]==0xd50323ff else 0xd65f03c0
        return w
    def add(name,words,calls,refs=None):
        parts['_lab_'+name]=(words,{i:v if v.startswith('_') else '_lab_'+v for i,v in calls.items()},refs or {})
    trap=0xd4200000
    prior,calls,refs=parts['_lab_sb_prefix']
    need(len(prior)==1286 and calls.pop(1284)=='_lab_same_boot','UIKit boundary')
    # Keep the original frame, pool argument, guard check and epilogue. Use
    # AUTIBSP + RET to match the common PAC hint prologue on both CPUs.
    w=[*prior[:1282],*b['main'][1282:1336],0xd50323ff,0xd65f03c0,
       prior[1283],prior[1284],0x14000000|((1254-1340)&0x3ffffff)]
    w[280]=0x14000000|(1338-280)
    w[1294:1307]=[trap]*13
    w[1327]=0x54000001|(((1294-1327)&0x7ffff)<<5)
    calls.update({1283:'_lab_ui_pool',1286:'_lab_fb_start',1288:'_lab_identity',1289:'_lab_fb_log',
                  1290:'_lab_identity',1292:'_lab_fb_disabled',1307:'_lab_fb_end19',1315:'_lab_kit_trace',
                  1321:'_lab_uikit',1339:'_lab_same_boot'})
    refs.update({1284:('_lab_fb_block',0,None),1316:('_lab_kit_app_name',2,None),1323:('_lab_guard_cell',9,9)})
    parts['_lab_sb_prefix']=(w,calls,refs)
    add('fb_cfg',frame('cfg',30),{4:'fb_hold1',7:'fb_dark',12:'fb_feature',18:'fb_sleep',
        22:'fb_watch',26:'fb_register',34:'fb_drop'},
        {8:('_lab_kit_power',0,None),10:('_lab_kit_timer',1,None),19:('_lab_kit_watchdog',2,None),
         23:('_lab_fb_extra_block',2,None)})
    add('fb_init',frame('init',19),{10:'fb_super'},
        {4:('_lab_fb_base',8,8),7:('_lab_kit_init_sel',8,'add1')})
    for key in ('dark','sleep','getdark','getsleep','getregister','getwatch'):
        add('fb_'+key,b[key],{})
    for key in ('watch','register'):
        add('fb_'+key,frame(key,11),{6:'fb_copy',15:'fb_replace'})
    add('fb_extra',b['extra'],{2:'fb_services'},{0:('_lab_fb_class',8,0)})
    w=frame('services',106)
    for i in (20,53): w[i:i+13]=[trap]*13
    calls={14:'identity',15:'fb_log',16:'identity',18:'fb_disabled',35:'fb_end21',42:'kit_trace',
           47:'identity',48:'fb_log',49:'identity',51:'fb_disabled',66:'fb_end21',72:'kit_trace',
           77:'identity',79:'fb_dependencies',80:'identity',82:'fb_idle',83:'identity',85:'fb_publish',
           86:'fb_end20',87:'fb_end19',92:'identity'}
    calls.update({i+2:'fb_service' for i in SERVICES})
    add('fb_services',w,calls,{i:(f'_lab_fb_owner{j}',8,0) for j,i in enumerate(SERVICES)})

    # Stop the nested setup call after the principal lookup. Return through
    # the saved registers without falling through into Apple's _run.
    def unwind(key,last,size):
        return [*[op|0x400000 for op in reversed(b[key][2:last])],
                0x910003ff|(size<<10),0xd65f03c0 if base else 0xd65f0fff]
    w=list(b['ui'][:79])
    if base: w[0]=nop
    w[21:59]=[trap]*38  # ActivePrewarm=1 unsupported
    w.extend([0xaa1703e1,0x94000000,*unwind('ui',6,144)])
    add('uikit',w,{10:'kit_hold2',12:'kit_hold22',16:'kit_env',65:'kit_trace',71:'kit_policy',
                    72:'_objc_autoreleasePoolPush',78:'kit_setup',80:'kit_finish'},
        {14:('_lab_kit_prewarm',0,None)})
    w=list(b['setup'])
    if base: w[0]=nop
    for i,j in [(44,78),(121,136),(144,172)]: w[i:j]=[trap]*(j-i)
    w[138]=nop  # only used by the unsupported empty-name fallback
    w.extend([0xaa1703e0,*unwind('setup',8,176)])
    slow=len(w)
    w[27]=0x54000001|((slow-27)<<5)
    w.extend(b['once'])
    w[-1]=0x14000000|((28-(slow+5))&0x3ffffff)
    calls={12:'kit_hold2',14:'kit_hold19',22:'kit_trace',30:'kit_queue',31:'identity',35:'kit_submit',
           37:'kit_prepare',38:'kit_state',84:'kit_trace',85:'kit_context',93:'kit_trace',115:'kit_ready',
           117:'kit_hold8',137:'kit_length',141:'kit_resolve',173:'identity',174:'kit_drop22',slow+4:'kit_once'}
    refs={23:('_lab_kit_token',8,8),32:('_lab_kit_async_block',1,None),39:('_lab_kit_mode',8,None),
          slow:('_lab_kit_token',0,None),slow+2:('_lab_kit_once_block',1,None)}
    for j in range(len(LOADERS)):
        i=94+7*j
        refs[i]=(f'_lab_kit_owner{j}',0,None)
        calls.update({i+2:'kit_loader',i+3:'identity',i+5:'kit_preload',i+6:'kit_drop22'})
    add('kit_setup',w,calls,refs)
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_UIKIT').replace('restore_ranges','uikit_ranges')


def lines():
    return ['LIBKERNEL SB FrontBoard 4 option blocks, 4 dark resets requested, sleep 1s twice and 3s twice',
            'LIBKERNEL SB FrontBoard 4 watchdog names, 4 service blocks, 8 guest endpoints per pass',
            'LIBKERNEL SB UIKit 4 UIApplicationMain entries, 1 once, 12 guest preload requests, 4 pools drained',
            'LIBKERNEL SB UIKit SpringBoard -> UISystemShellApplication -> UIApplication -> UIResponder -> NSObject, 4 lookups']


def continuation(cache,entry,result):
    def follow(pc): return resolve(cache,pc,audit.u32(cache.read(pc,4),0))
    ui=follow(entry+1321*4)
    setup=follow(ui+78*4)
    def framework(name,private=True):
        group='PrivateFrameworks' if private else 'Frameworks'
        return f'/System/Library/{group}/{name}.framework/{name}'
    bindings=[(entry+1286*4,framework('FrontBoard'),'_FBSystemShellInitialize'),
              (setup+37*4,framework('ImageIO',False),'_CGInitializeImageIO'),
              (setup+38*4,'/usr/lib/system/libdyld.dylib','_dyld_get_program_sdk_version'),
              (setup+85*4,framework('BackBoardServices'),'_BKSDisplayServicesStart'),
              (setup+115*4,framework('UIKitCore'),'_UIApplicationInitialize'),
              (setup+141*4,framework('Foundation',False),'_NSClassFromString')]
    for pc,lib,symbol in bindings:
        need(follow(pc)==export(cache,lib,symbol),'Startup adapter '+symbol)
    callback='_GSEventRegisterEventCallBack'
    need(hashlib.sha256(cache.read(setup+175*4,20)).hexdigest()==
         'a21c2afc9ff5f32f9abdbfd6d0b389da8d4d93ef8e470840cf570a9135a2c037' and
         follow(setup+179*4)==export(cache,framework('GraphicsServices'),callback),'Next event registration')
    # Further call sites are a static roadmap, including both event modes.
    later=[]
    for i,owner,symbol in [(219,'GraphicsServices','_GSEventInitializeAsExtension'),
                           (223,'GraphicsServices','_GSEventInitialize'),
                           (227,'GraphicsServices','_GSEventPushRunLoopMode'),
                           (251,'UIKitCore','_UIApplicationInstantiateSingleton'),
                           (280,'FrontBoardServices','_FBSWorkspaceInitialize')]:
        need(follow(setup+i*4)==export(cache,framework(owner),symbol),'Later UIKit call '+symbol)
        later.append(dict(word=i,symbol=symbol,executed=False))
    result['pool_pop']=result.pop('next_call')
    result['pool_pop']['executed']=True
    ordered=list(SERVICES.values())
    ordered.insert(3,'idleTimerService')
    result['frontboard']=dict(word=1286,adapter='guest',options=True,registration=True,
                              guest_services=ordered)
    result['uikit'].update(executed=True,setup_word=78,setup_stop=175,loaders=LOADERS,
                           principal_lookup='guest class registry',run=False,
                           adapters=[symbol for _,_,symbol in bindings],sdk='27.0',later_sites=later)
    result['next_call']=dict(image=framework('GraphicsServices'),scope='setup',word=179,
                             symbol=callback,executed=False)


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['uikit'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='UIKit source '+key,'Unexpected UIKit control failure '+str(exc))
            else: raise AssertionError('Accepted changed UIKit input '+key)
    print('PASS',len(report['uikit']),'altered UIKit ranges rejected')
    # Check the unexecuted callback independently from the guest and its logs.
    cache=read_source(lab,PINS,'UIKit').cache
    entry=report['sb_entry']['entry']
    pc=report['uikit']['setup'][0]+175*4
    for i in range(5):
        def altered(base,n):
            data=read(cache,base,n)
            if (base,n)!=(pc,20): return data
            offset=4*i
            return data[:offset]+bytes([data[offset]^1])+data[offset+1:]
        with patch.object(cache,'read',altered):
            try: continuation(cache,entry,{})
            except ValueError as exc:
                need(str(exc)=='Next event registration','Unexpected callback failure '+str(exc))
            else: raise AssertionError('Accepted changed callback setup word '+str(i+175))
    print('PASS 5 altered event registration words rejected')
