"""Relocate the 24A446 Chrono observer, session cache and Backlight host setting."""
from inventory import audit
from entry_model import resolve, export, page, OBJC
import struct
from frameworks import need
from startup_source import read_source
import restore_model

PINS={
    'main':(1282,'e213a2346fa89114efc31caf592734c7349914f125489c3c8bfe2d4d00c7e74a'),
    'chrono':(32,'5427cbfb57c9977a90041df1e4b920191b9748961f71adcb1f9a9f58a2e74482'),
    'co_once':(5,'9715cf2a3d2be20387d44abf4cd12654a5493e8b930231470e52b3121824f6f5'),
    'init':(130,'cbc1f74dd2256a9eb52736b420ee7019b129d8e17aa7e5ed66e514ef543959a9'),
    'widget':(13,'7f8813f258320f0f5c77e229bdb3b0ea8871169ad7f0d6bd3d276c45522fa73c'),
    'control':(15,'766509fd350cb1c96982d3aa1b1e2800c6f50e8454693ac79f78d3cd2a7051cc'),
    'wi':(20,'982f5765d749907da5db5680518cd5ad81930309141e2a7c506280fc6badcd41'),
    'co':(26,'cb98f704098e9af3056fd5b17d76ec764868dbd37cb5a14b6a5de1af12285999'),
    'options':(2,'aa01ee5c6da61da61f649c88d537b4d312416b76b54f51c32d08c27f8c75b243'),
    'full':(39,'aa554c51bf0605ee3651c9d7a141b73fc8faf06676e2478ec5908a688f501e23'),
    'provider':(27,'99c47188079c2a7a03803e4b082305f3261e3555d88b301c21213ca11dc3c2b5'),
    'containers':(29,'9045ae172338a9300648e171bc5c5cbdc64a566387acb0fbb1d5f30757334681'),
    'event':(21,'9fd9b76254a3f8bd9f25a0baa5fc0b27e55f7024a07c1f3c13f5fe1c094aa137'),
    'change':(38,'91705a27d44bd676ff985f85fef8938f48acbe79f97e3a0fcd9c1d511beaa20a'),
    'notify':(3,'8464639d2fe6c19ffe18f8d9eba8bc1594c4d8915acda9add6fc542ea6dfe56e'),
    'handler':(63,'1adc4fed756920a8ececc2f434117061589b5f7d3e46e68f67ef9c298bd8c991'),
    'test':(102,'51c4b37bb2367d1e5744e5ef08f140a48f6f8aa07a154c76d6fe4a3dc73e8cf4'),
    'filter':(21,'9245d31970e04a144c1bba0831f754d051fe41c636e1f097430b79798b302211'),
    'match':(3,'97a50020013871a5a86bc312b4b769bdc583e1a582d07c047e8ed3919275b4cc'),
    'scan':(43,'ef6b4712419453361edb0895e6745f496ecf787e1df5d0f21617c92937074845'),
    'session':(35,'bceb7254eff1e5b90fe09da359f0aa5a9b6f6bfe28936ae6a762f2d19dd50db2'),
    'se_once':(5,'6a4cb4e8d61aad9e34c155767b03743141b5639f64086e5f3c45dd0e1ec3c495'),
    'early':(4,'eac96dcb656ed690ab87646dc39f3ce4dccb641db57ce813017dd8dbe35fcc9b'),
    'host':(19,'64cf4e06c6ab69fae0e2c294b563af680d4ef32d6293ac9497b762f3fb100012'),
    'read':(16,'775f7281e7628d111f6da232c42284b94a64af62cc9f0e944443daf2f9215823'),
}

QUEUE='com.apple.chronoservices.SBChronoApplicationProcessStateObserver'
POINT='com.apple.widgetkit-extension'
SLOTS={'wi':[(4,8),(7,16)],'co':[(4,10),(7,11),(10,9),(13,8)],
       'full':[(11,24),(14,16),(17,8),(20,32)]}


def inspect(lab,report):
    s=read_source(lab,PINS,'Chrono')
    code,method,ptr,pair=s.code,s.method,s.ptr,s.pair
    main=code('main',report['sb_entry']['entry'])
    chrono=s.named(main+1266*4,'SBChronoApplicationProcessStateObserver')
    image=s.named(main+1271*4,'SBFMappedImageCache')
    for i,n in [(1268,'sharedInstance'),(1273,'sessionCache'),(1277,'removeAllImagesWithCompletion:'),
                (1281,'earlyInitialization')]: s.selector(main+4*i,n)
    for key,short,owner,sel in [('chrono','co',chrono,'sharedInstance'),('session','se',image,'sessionCache')]:
        getter=code(key,method(ptr(owner),sel))
        once=code(short+'_once',s.target(getter+52))
        need(pair(once)==pair(getter,8) and ptr(pair(once+8)+16)==getter+68 and
             pair(getter+16,8)==pair(getter+(23 if key=='chrono' else 26)*4,8),'Once '+key)
    s.selector(getter+100,'initWithUniqueIdentifier:')
    need(s.string(ptr(pair(getter+92)+16))=='Session' and
         method(ptr(image+8),'initWithUniqueIdentifier:')==report['migration']['init'][0],'Session initializer')
    init=code('init',method(chrono,'init'))
    need(s.u(s.ro(chrono)+8)==32 and pair(init+96*4)==init+120*4,'Observer capture')
    owners={}
    for i,k,name,size in [(16,'options','WidgetExtensionProviderOptions',40),(20,'wi','WidgetDescriptorsPredicate',17),
                          (25,'co','ControlDescriptorsPredicate',12),(37,'provider','WidgetExtensionProvider',88),
                          (45,'event','InteractionEventService',16)]:
        cls=s.named(init+i*4,'CHS'+name)
        need(s.u(s.ro(cls)+8)==size,'Class layout '+name)
        owners[k]=cls
    code('widget',method(ptr(owners['wi']),'visible'))
    code('control',method(ptr(owners['co']),'visible'))
    wi=code('wi',method(owners['wi'],'init'))
    co=code('co',method(owners['co'],'initIncludingVisible:hidden:'))
    prefix='initWithWidgetsPredicate:controlsPredicate:'
    code('options',method(owners['options'],prefix))
    full=code('full',method(owners['options'],prefix+'includeIntents:'))
    need(method(owners['options'],prefix+'liveActivitiesPredicate:includeIntents:')==full+12,'Options initializer')
    for key,a in [('wi',wi),('co',co),('full',full)]:
        for i,offset in SLOTS[key]:
            need(s.q(pair(a+i*4,8))==offset,'Predicate offset '+key)
    provider=code('provider',method(owners['provider'],'initWithOptions:'))
    event=code('event',method(owners['event'],'init'))
    need(s.named(provider+32,'CHSChronoServicesConnection')==s.named(event+24,'CHSChronoServicesConnection'),
         'Chrono connection')
    containers=code('containers',method(owners['provider'],'containers'))
    change=code('change',method(chrono,'applicationProcessStateDidChange:'))
    notify=code('notify',pair(change+84))
    handle=code('handler',method(chrono,'_queue_handleApplicationProcessStateDidChangeIfNecessary:'))
    need(s.string(ptr(ptr(pair(handle+72))+16))=='previousProcessState','Prior state key')
    test=code('test',method(chrono,'_shouldInformChronoForApplication:'))
    s.named(test+40,'LSApplicationRecord')
    filt=code('filter',ptr(pair(test+120)+16))
    match=code('match',resolve(s.cache,filt+48,s.u(filt+48)))
    need(s.string(ptr(pair(match)+16))==POINT,'Extension identifier')
    scan=code('scan',pair(test+284))
    for a,i,j,size in [(init,92,99,40),(change,15,19,48),(test,67,74,40)]:
        need(s.q(pair(a+i*4,8))==0xc0000000 and s.q(pair(a+j*4)+8)==size,'Block layout')
    need(s.q(pair(test+208,8))==0x2020000000,'Byref layout')
    for a,items in [(init,{22:'visible',27:'visible',33:prefix,41:'initWithOptions:',125:'containers'}),
                    (provider,{10:'sharedInstance',18:'initWithConnection:providerOptions:eduProvider:'}),
                    (event,{8:'sharedInstance',13:'initWithConnection:'}),
                    (containers,{7:'_widgetExtensionSet',10:'widgetExtensionContainers',15:'setWithArray:'}),
                    (notify,{2:'_queue_handleApplicationProcessStateDidChangeIfNecessary:'}),
                    (handle,{10:'object',14:'userInfo',22:'objectForKey:',27:'isForeground',30:'processState',
                             33:'isForeground',40:'_shouldInformChronoForApplication:',44:'bundleIdentifier',
                             49:'applicationEnteredForegroundWithBundleID:'}),
                    (test,{27:'applicationExtensionRecords',32:'bs_filter:',37:'count',
                           46:'widgetExtensionContainerForContainerBundleIdentifier:',57:'localExtensions',
                           79:'enumerateObjectsUsingBlock:'}),
                    (filt,{6:'extensionPointRecord',9:'identifier'}),
                    (scan,{11:'orderedDescriptors',19:'orderedControlDescriptors'})]:
        for i,name in items.items(): s.selector(a+4*i,name)
    for i,label in [(62,QUEUE),(80,QUEUE+'-init')]: need(s.string(pair(init+4*i))==label,'Chrono queue')
    for a,i,name in [(init,53,'queue_attr_make_with_autorelease_frequency'),(init,58,'queue_attr_make_with_qos_class'),
                     (init,65,'queue_create'),(init,106,'async'),(change,30,'async')]:
        pc=a+4*i
        need(ptr(pair(resolve(s.cache,pc,s.u(pc))))==export(s.cache,'/usr/lib/system/libdispatch.dylib','_dispatch_'+name),
             'Chrono dispatch '+name)
    early=code('early',method(ptr(s.named(main+1279*4,'BLSHService')),'earlyInitialization'))
    runtime=s.named(early,'BLSRuntime')
    s.selector(early+12,'setIsHostProcess:')
    host=code('host',method(ptr(runtime),'setIsHostProcess:'))
    read=code('read',method(ptr(runtime),'isHostProcess'))
    need(pair(host+20)==pair(read+16) and pair(host+36)==pair(read+32),'Shared Backlight lock and byte')
    for i,j,name in [(8,7,'lock'),(18,11,'unlock')]:
        symbol=export(s.cache,'/usr/lib/system/libsystem_platform.dylib','_os_unfair_lock_'+name)
        for a in (host+4*i,read+4*j): need(resolve(s.cache,a,s.u(a))==symbol,'Backlight '+name)
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['chrono'],'Changed Chrono inputs')
    base=arch=='baseline'
    nop=0xd503201f
    def frame(k,ret,start=0,end=None,pac=0):
        w=list(b[k][start:end])
        if base:
            need(w[pac]==0xd503237f and w[ret] in (0xd65f0fff,0xd50323ff),'Chrono frame '+k)
            w[pac]=nop
            w[ret]=nop if w[ret]==0xd50323ff else 0xd65f03c0
        return w
    def add(name,words,calls,refs=None):
        parts['_lab_'+name]=(words,{i:v if v.startswith('_') else '_lab_'+v for i,v in calls.items()},refs or {})
    prior,calls,refs=parts['_lab_sb_prefix']
    need(len(prior)==1257 and calls.pop(1256)=='_lab_same_boot','Chrono boundary')
    w=[*prior[:1254],*b['main'][1254:],0x14000004,prior[1255],prior[1256],0x14000000|((1254-1285)&0x3ffffff)]
    w[280]=0x14000000|(1283-280)
    # The existing frame checkpoint owns these references until it verifies
    # the restored file and build values. Record the exact release order.
    for i,reg in [(1254,21),(1256,8),(1257,24),(1259,8),(1261,8),(1263,8),(1264,20),(1265,25)]:
        calls[i]=f'_lab_ch_defer{reg}'
    calls.update({1268:'_lab_ch_get',1270:'_lab_ch_seen',1273:'_lab_session_get',1274:'_lab_session_hold',
                  1277:'_lab_session_clear',1278:'_lab_session_drop19',1281:'_lab_early',1284:'_lab_same_boot'})
    refs.update({1266:('_lab_ch_class',8,0),1271:('_lab_image_class',8,0),1279:('_lab_bls_class',8,0)})
    parts['_lab_sb_prefix']=(w,calls,refs)
    for key,short,name in [('chrono','co','ch'),('session','se','session')]:
        sym='_lab_'+name
        add(name+'_get',frame(key,15,0,17,10),{9:'identity',13:name+'_once'},
            {0:(sym+'_token',8,8),4:(sym+'_value',8,0)})
        add(name+'_once',b[short+'_once'],{4:'once_'+name},{0:(sym+'_token',0,None),2:(sym+'_block',1,None)})
    add('ch_make',frame('chrono',10,17),{5:'ch_new',14:'ch_previous'},
        {3:('_lab_ch_class',8,0),6:('_lab_ch_value',8,'replace')})
    init=frame('init',119,0,120)
    if base: init[90]=init[98]=nop
    add('ch_init',init,{13:'ch_super',18:'ch_alloc',22:'widget_visible',23:'identity',27:'control_visible',
        28:'identity',33:'ch_options',35:'ch_drop22',36:'ch_drop21',39:'ch_alloc',41:'provider_init',
        44:'ch_drop8',47:'event_new',50:'ch_drop8',53:'ch_attrs',54:'identity',58:'ch_qos',59:'identity',
        61:'ch_drop22',65:'ch_queue',68:'ch_drop8',71:'ch_attrs',72:'identity',76:'ch_qos',77:'identity',
        79:'ch_drop22',83:'ch_queue',102:'ch_hold19',106:'ch_submit',108:'ch_drop8',109:'ch_drop22',
        110:'ch_drop23',111:'ch_drop21',112:'ch_drop20'},
        {7:('_lab_ch_class',8,8),10:('_lab_init_name',8,'add1'),16:('_lab_cho_class',8,0),
         20:('_lab_widget_class',8,0),25:('_lab_control_class',8,0),37:('_lab_provider_class',8,0),
         45:('_lab_event_class',8,0),62:('_lab_ch_label',0,None),80:('_lab_ch_start_label',0,None),
         86:('_lab_stack_class',16,16),92:('_lab_block_flags',9,'flags'),
         96:('_lab_ch_warm',16,None),99:('_lab_ch_desc',8,None)})
    add('ch_warm',frame('init',9,120),{5:'ch_containers',7:'ch_consume'})
    add('widget_visible',frame('widget',8),{5:'ch_alloc',6:'widget_init',12:'identity'},{3:('_lab_widget_class',8,0)})
    add('control_visible',frame('control',10),{5:'ch_alloc',8:'control_init',14:'identity'},{3:('_lab_control_class',8,0)})
    for key,name,cls,idx in [('wi','widget_init','widget',10),('co','control_init','control',16)]:
        data={i:(f'_lab_ch_off{v}',8,8) for i,v in SLOTS[key]}
        data.update({idx:(f'_lab_{cls}_class',8,8),idx+3:('_lab_init_name',8,'add1')})
        add(name,frame(key,idx+9),{idx+6:'ch_super'},data)
    add('ch_options',b['options'],{1:'ch_intents'})
    add('ch_intents',b['full'][:3],{2:'ch_full'})
    data={i-3:(f'_lab_ch_off{v}',8,8) for i,v in SLOTS['full']}
    data.update({20:('_lab_cho_class',8,8),23:('_lab_init_name',8,'init21')})
    add('ch_full',frame('full',35,3),{25:'ch_hold2',26:'ch_hold20',27:'ch_hold19',30:'ch_super'},data)
    add('provider_init',frame('provider',26),{6:'ch_hold2',10:'ch_connection',11:'ch_hold',
        18:'ch_attach',20:'ch_drop21',21:'ch_drop19'},
        {8:('_lab_connection_class',8,0),13:('_lab_edu',4,None)})
    add('event_init',frame('event',20),{8:'ch_connection',9:'ch_hold',13:'ch_attach_event',15:'ch_drop20'},
        {6:('_lab_connection_class',8,0)})
    add('ch_containers',frame('containers',24),{7:'ch_extensions',8:'ch_hold',10:'ch_array',11:'ch_hold',
        15:'ch_set',16:'ch_hold',18:'ch_drop20',19:'ch_drop19',28:'identity'},{5:('_lab_set_class',8,21)})
    change=frame('change',37)
    if base: change[13]=change[23]=nop
    add('ch_change',change,{6:'ch_hold2',26:'ch_hold',30:'ch_submit',32:'ch_drop8',33:'ch_drop19'},
        {9:('_lab_stack_class',16,16),15:('_lab_block_flags',9,'flags'),19:('_lab_image_desc',9,None),
         21:('_lab_ch_notify',16,None)})
    add('ch_notify',b['notify'],{2:'ch_handle'})
    add('ch_handle',frame('handler',58),{8:'ch_hold2',10:'ch_object',11:'ch_hold',14:'ch_info',15:'ch_hold',
        17:'ch_drop20',22:'ch_previous_state',23:'ch_hold',25:'ch_drop21',27:'ch_foreground',
        30:'ch_process',31:'ch_hold',33:'ch_foreground',35:'ch_drop22',40:'ch_should',44:'ch_bundle',
        45:'ch_hold',49:'ch_enter',50:'ch_drop21',51:'ch_drop20',62:'ch_drop'},
        {18:('_lab_prior_key',8,None)})
    test=frame('test',101)
    if base: test[65]=test[73]=nop
    add('ch_should',test,{8:'ch_hold2',12:'ch_record',15:'ch_bundle',16:'ch_hold',22:'ch_lookup',
        24:'ch_drop21',27:'ch_records',28:'ch_hold',32:'ch_filter',33:'ch_hold',35:'ch_drop23',
        37:'ch_count',41:'ch_bundle',42:'ch_hold',46:'ch_container',47:'ch_hold',49:'ch_drop23',
        57:'ch_local',58:'ch_hold',79:'ch_enumerate',80:'ch_drop23',86:'ch_dispose',87:'ch_drop22',
        92:'ch_drop21',93:'ch_drop20',94:'ch_drop19'},
        {10:('_lab_ls_class',8,0),30:('_lab_filter_token',2,None),52:('_lab_byref_flags',8,'flags'),
         61:('_lab_stack_class',16,16),67:('_lab_block_flags',9,'flags'),71:('_lab_ch_scan',16,None),
         74:('_lab_ch_desc',8,None)})
    add('ch_filter_one',frame('filter',20),{6:'ch_point',7:'ch_hold',9:'ch_identifier',10:'ch_hold',
        12:'ch_match',14:'ch_drop20',15:'ch_drop19'})
    add('ch_match',b['match'],{2:'ch_equal'},{0:('_lab_point_name',1,None)})
    add('ch_scan',frame('scan',38),{9:'ch_hold1',11:'ch_widgets',12:'ch_hold',14:'ch_count',16:'ch_drop21',
        19:'ch_controls',20:'ch_hold',22:'ch_count',24:'ch_drop22',25:'ch_drop21',42:'ch_drop'})
    add('session_make',frame('session',13,17),{5:'session_alloc',8:'session_init',17:'session_previous'},
        {3:('_lab_image_class',8,0),6:('_lab_session_name',2,None),9:('_lab_session_value',8,'replace')})
    # Reuse the inherited cache methods with a separate queue and stores.
    for name,overrides in [
            ('image_init',{6:'session_name_hold',12:'session_factory',13:'phold',17:'session_options',
                           18:'identity',20:'pdrop22',24:'session_configure',26:'session_options_drop21',27:'session_name_drop19'}),
            ('image_clear',{7:'session_nil',10:'session_check',34:'session_enqueue'}),
            ('image_invoke',{8:'session_memory',11:'session_memory',14:'session_manager',
                             19:'session_unlink',26:'session_mkdir',40:'session_release'}),
            ('fm_remove',{2:'session_remove'}),('fm_create',{1:'session_create'}),
            ('current_factory',{5:'session_new_provider'})]:
        words,links,data=parts['_lab_'+name]
        links=links|{i:'_lab_'+sym for i,sym in overrides.items()}
        if name=='image_clear': data=data|{25:('_lab_session_invoke',16,None)}
        label={'fm_remove':'session_unlink','fm_create':'session_mkdir'}.get(name,'session_'+name.split('_')[1])
        parts['_lab_'+label]=(words,links,data)
    add('early',b['early'],{3:'host_set'},{0:('_lab_bls_runtime',8,0)})
    add('host_set',frame('host',14),{8:'_os_unfair_lock_lock',18:'_os_unfair_lock_unlock'},
        {5:('_lab_host_lock',20,None),9:('_lab_host_byte',8,'host_store')})
    add('host_read',frame('read',15),{7:'_os_unfair_lock_lock',11:'_os_unfair_lock_unlock'},
        {4:('_lab_host_lock',19,None),8:('_lab_host_byte',8,'host_read')})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')

def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_CHRONO').replace('restore_ranges','chrono_ranges')


def lines():
    return ['LIBKERNEL SB Chrono 4 requests, 1 observer, 2 queues, 1 provider, 1 warmup, 2 unique containers',
            'LIBKERNEL SB Chrono 6 changes, 4 foreground transitions, 3 widget matches, 1 interaction',
            'LIBKERNEL SB Chrono 1 session cache, 4 queued, 8 memory clears, 4 directory resets',
            'LIBKERNEL SB Chrono Backlight host 4 clear before, 4 set after, lock released']


def continuation(cache,entry,result):
    result['chrono'].update(executed=True,stop=1282,queues=[QUEUE,QUEUE+'-init'],extension=POINT,
                            services='guest records and connection, serialized queue delivery')
    result['session_cache']=dict(executed=True,word=1273,name='Session',storage='guest ramfs')
    result['backlight']=dict(executed=True,word=1281,host=True,display=False)
    # Static evidence only. The harness handles pool drainage itself and
    # does not enter UIKit. Validate both the destination and the arguments.
    def word(i): return audit.u32(cache.read(entry+i*4,4),0)
    def pointer(addr): return cache.maps[0][0]+(struct.unpack('<Q',cache.read(addr,8))[0]&0x3ffffffff)
    stub=resolve(cache,entry+1283*4,word(1283))
    x,y=struct.unpack('<II',cache.read(stub,8))
    need(word(1282)==0xf9402be0 and x&0x9f00001f==0x90000011 and y&0xffc003ff==0x91000231
         and pointer(page(stub,x)+(y>>10&4095))==
         export(cache,OBJC,'_objc_autoreleasePoolPop'),'Next pool pop')
    result['next_call']=dict(word=1283,symbol='_objc_autoreleasePoolPop',executed=False)
    ui='/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore'
    addr=page(entry+1316*4,word(1316))+(word(1317)>>10&4095)
    name=audit.string(cache.read(pointer(addr+16),64),0)
    need(word(1316)&0x9f00001f==0x90000002 and word(1317)&0xffc003ff==0x91000042
         and name=='SpringBoard' and [word(i) for i in range(1318,1321)]==[0xb9405fe0,0xf94033e1,0xaa0203e3]
         and word(1321)>>26==37 and resolve(cache,entry+1321*4,word(1321))==export(cache,ui,'_UIApplicationMain'),
         'UIKit entry and arguments')
    result['uikit']=dict(word=1321,image=ui,symbol='_UIApplicationMain',principal=name,delegate=name,executed=False)


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['chrono'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Chrono source '+key,'Unexpected Chrono control failure '+str(exc))
            else: raise AssertionError('Accepted changed Chrono input '+key)
    print('PASS',len(report['chrono']),'altered Chrono ranges rejected')
    # Keep the next-call report independent of marker strings in runtime logs.
    cache=read_source(lab,PINS,'Chrono').cache
    entry=report['sb_entry']['entry']
    for i in (1282,1316,1317,1318,1319,1320,1321):
        def altered(base,n):
            data=read(cache,base,n)
            if (base,n)!=(entry+i*4,4): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(cache,'read',altered):
            try: continuation(cache,entry,{'chrono':{}})
            except ValueError as exc:
                expected='Next pool pop' if i==1282 else 'UIKit entry and arguments'
                need(str(exc)==expected,'Unexpected continuation failure '+str(exc))
            else: raise AssertionError('Accepted altered continuation at '+str(i))
    print('PASS 7 altered pool and UIKit call-site words rejected')
