"""Status services and application controller paths in the 24A446 cache."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'status':(338,'2132f91e5c746486341d2a8f507ab8a2e0b7e57f58c368f598c1933752f03e3a'),
    'launch':(71,'1fdb87a8273e61b73b5f7a9dcf61a2b3d34b115fbd564151ed0a358a1e50d722'),
    'batch':(39,'2c75a0f2fb5a1adf4228c814c63b86013045645bac8846bf0426dc3b604ae4d4'),
    'session':(47,'243267e6a1afbe97253e77f8835505110d11f240bf85baa364979bb4d1171de9'),
    'resolve':(43,'c8e638b477b9e3e9db066782f48564fb09403d07ff76fc26684af39425830171'),
    'location':(29,'0c7200d75eb84dfd48cddce547ae1a13f557a80296560d2918869bf12bee8475'),
    'media':(29,'c7fde4dbd85050abe16151cfdb743066574db8c57602a084700a4cd4ef18f9e9'),
    'register':(3,'ebb380292d551068b9866e03c524af654c5754f8a255bcf7742da3d5afa82250'),
    'handler':(58,'c83c4c0da0370bcc21c9534b2b94e9787af90c7541349b1d0eebd0e9f7b5386d'),
    'update':(6,'4bb4a6d8e14fcbf2d654b9c84af8df2f1eb42f9598fdd8bb16bffc1606d9fd74'),
    'controller':(187,'9a63638f3a42d0a1908b42fe397104e9609f5287dd28eac713046a1cf0d63d87'),
    'restrict':(32,'cfa9ec8afaf94ffc76288271ddaa2e98a2577f47a03b865f03eb014f61219e02'),
    'monitor':(36,'618cbd3e2043774a849145eefea1da8a2f1e7f01ca26e7320aabfe6fadd97531'),
    'installed':(78,'823bb86069ab0eee1d1b1162966cff500344be71ffe7d427f3ea22bbe79b5044'),
    'placeholder':(53,'5c18270761dd7e9b6ed8d0df7e91aec465bfdb7c158f76205bc8e247fdc0aadb'),
    'lookup':(27,'78547a36165fd80cedc42b02f797ea674966ebe11e9988374f6c329bb9526ba6'),
    'locked':(2,'04c7caaa1a4502c03dc1c80768c7a9947a21bf9d01aacdc58c62574634ede361'),
}

# SpringBoard ivars read from the corresponding signed offset cells.
SLOTS={43:1208,60:1224,69:1200,86:1232,104:1216,113:1240,288:1744,299:1784,
       315:1752,338:1768,352:1776}


def inspect(lab,report):
    s=read_source(lab,PINS,'Controller')
    code,m=s.code,s.method
    status=report['composition']['status'][0]
    did=report['composition']['did'][0]
    code('status',status+40*4)
    code('launch',did+27*4)
    resolver=s.named(status+40*4,'STAttributedEntityResolver')
    batch=code('batch',m(resolver,'beginBatchResolutionSession'))
    session=s.named(batch+24,'STAttributedEntityResolutionSession')
    code('session',m(session,'initWithEntityResolver:identityResolver:cache:'))
    code('resolve',m(session,'resolveEntity:'))
    for i,key in [(49,'location'),(75,'media')]:
        obj=s.named(status+i*4,'ST'+key.title()+'StatusDomainDisplayNameTransformer')
        code(key,m(obj,'initWithEntityResolver:'))
    server=s.named(status+44,'STStatusServer')
    code('register',m(server,'addDataTransformer:forDomain:'))
    for i,name in [(54,'beginBatchResolutionSession'),(80,'beginBatchResolutionSession'),
                   (273,'setHandler:'),(275,'activate'),(278,'currentAttributions'),(283,'setDynamicAttributions:')]:
        s.selector(status+i*4,name)
    for i in (96,100,122,126): s.selector(status+i*4,'addDataTransformer:forDomain:')
    handler=code('handler',s.pair(status+262*4))
    update=code('update',s.pair(handler+33*4))
    s.selector(update+20,'setDynamicAttributions:')
    for i,offset in SLOTS.items():
        need(s.u(s.pair(status+i*4,4))==offset,'Status slot '+str(i))
    need(s.u(s.pair(did+59*4,4))==1744 and s.u(s.pair(did+64*4,4))==2360,'Controller slots')
    app=s.named(did+56*4,'SBApplicationController')
    s.selector(did+63*4,'initWithTelephonyStateProvider:')
    init=code('controller',m(app,'initWithTelephonyStateProvider:'))
    # Verify the next calls independently of the copied prefixes.
    s.named(init+187*4,'FBDisplayManager')
    s.selector(init+189*4,'mainConfiguration')
    s.named(did+98*4,'SBSceneHostingExternalSettingsModifierServiceSingleton')
    s.selector(did+100*4,'startService')
    rc=s.named(init+31*4,'SBApplicationRestrictionController')
    code('restrict',m(rc,'initWithDataSource:telephonyStateProvider:'))
    for key,i in [('monitor',70),('installed',132),('placeholder',154)]:
        code(key,s.pair(init+i*4))
    for i,name in [(81,'monitorWithConfiguration:'),(95,'setPrefetchedKeys:'),
                   (144,'setInstalledApplicationFilter:'),(165,'setPlaceholderFilter:'),
                   (180,'installedApplicationWithBundleIdentifier:')]: s.selector(init+i*4,name)
    code('lookup',m(app,'applicationWithBundleIdentifier:'))
    code('locked',m(app,'_lock_applicationWithBundleIdentifier:'))
    for owner,size in ((app,120),(rc,107),(resolver,48),(session,48),(server,40)):
        need(s.u(s.ro(owner)+8)==size,'Status object size')
    need(set(PINS)==set(s.ranges),'Controller inventory')
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['controller'],'Changed controller input')
    base=arch=='baseline'
    trap,nop=0xd4200000,0xd503201f
    ret=0xd65f03c0 if base else 0xd65f0fff
    def add(key,w,calls,refs=None):
        parts['_lab_st_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})
    def frame(key,*ends,sign=()):
        w=list(b[key])
        if base:
            need(w[0]==0xd503237f,'Controller prologue '+key)
            w[0]=nop
            for i in ends:
                need(w[i] in (0xd65f0fff,0xd50323ff),'Controller exit '+key)
                w[i]=nop if w[i]==0xd50323ff else ret
            for i in sign: w[i]=nop
        return w
    def unwind(w,last,size):
        return [*[op|0x400000 for op in reversed(w[2:last])],0x910003ff|(size<<10),ret]
    def stop(w,branches):
        for i in branches: w[i]=(w[i]&~0xffffe0)|((len(w)-i)<<5)
        w.append(trap)
    def ref(name,reg=0,load=None): return ('_lab_st_'+name,reg,load)
    def offset(n,reg=8):
        return ref('off'+str(n),8,'offset' if reg==8 else 'st_signed'+str(reg))
    def stack(): return ('_lab_ev_stack',16,16)
    def desc(): return ref('descriptor',8)
    def flags(reg): return ('_lab_ev_block_flags',reg,'st_double8' if reg==9 else 'flags')

    # Run the non-feature status path to its own return and release both weak slots.
    w,calls,refs=parts['_lab_ca_status']
    w=w[:40]+list(b['status'])
    w[135:251]=[trap]*116
    if base:
        w[257]=w[264]=nop
        w[377]=ret
    for i,n in SLOTS.items():
        refs[i]=offset(n,{69:27,288:20,315:21,338:23}.get(i,8))
    refs.update({40:ref('resolvers',24,'st_resolvers'),49:ref('location_class'),
        75:ref('media_class'),101:ref('background_class'),110:ref('items_class'),
        130:ref('feature',0),133:('_lab_ev_block_flags',8,'st_block_flags'),253:stack(),
        262:ref('handler',16),265:desc(),285:ref('phone_class'),294:ref('sensor_class'),
        312:ref('radio_class'),335:ref('device_class'),344:ref('telephony_class')})
    def bind(**groups):
        for fn,indices in groups.items():
            for i in indices: calls[i]='_lab_'+fn
    bind(st_alloc=[42,51,68,77,103,112,287,296,314,337,346],ev_old8=[48,65,74,91,109,118],
         st_batch=[54,80],identity=[55,81,279],st_location=[59],st_media=[85],
         ws_drop21=[66,92],st_register=[96,100,122,126],st_weak=[129],st_disabled=[132],
         st_copy=[270],st_set_handler=[273],st_activate=[275],st_current=[278],st_dynamic=[283],
         ws_drop20=[284],ev_old9=[293,304,320,343,357],st_sensor=[298],st_trace=[311,327,334,364],
         st_telephony=[351],st_destroy=[366,368])
    parts['_lab_ca_status']=(w,calls,refs)

    # The log-disabled path brackets controller creation with launch traces.
    w,calls,refs=parts['_lab_ca_did']
    w=w[:27]+list(b['launch'])+w[27:]
    w[32:47]=[trap]*15
    w[76:91]=[trap]*15
    bind(st_log=[27,71],identity=[28,72],st_disabled=[30,74],ws_drop19=[49,91],
         st_trace=[55,97],st_alloc=[58],st_controller=[63],ev_old9=[70])
    refs.update({56:ref('app_class'),59:offset(1744),64:offset(2360)})
    parts['_lab_ca_did']=(w,calls,refs)

    add('batch',frame('batch',30),{8:'st_alloc',12:'st_x8',14:'st_identity_session',15:'identity',
        22:'st_session',24:'ws_drop22',25:'ws_drop21',34:'identity'},{6:ref('session_class')})
    add('session',frame('session',46),{12:'ws_arg23',14:'ws_arg22',16:'ws_arg20',24:'st_super',
        29:'st_store',32:'st_store',35:'st_store',36:'st_ignore',37:'ws_drop21',38:'ws_drop19'},
        {18:ref('session_class',8),21:('_lab_kit_init_sel',8,'add1')})
    for key in ('location','media'):
        add(key,frame(key,28),{8:'ws_arg19',16:'st_super',21:'st_store',22:'ws_drop20'},
            {10:ref(key+'_class',8),13:('_lab_kit_init_sel',8,'add1')})
    add('register',b['register'],{2:'st_register_domain'})
    add('resolve',frame('resolve',34),{7:'st_key',8:'identity',12:'st_x8',15:'st_cached',
        16:'identity',19:'ws_arg21',24:'st_resolve_miss',25:'identity',27:'ws_drop21',
        28:'ws_drop20',29:'ws_drop19',38:'identity'})
    add('handler',frame('handler',57,sign=(25,35)),{7:'st_x1',10:'st_load',38:'ws_arg20',40:'ws_arg19',
        46:'st_modify',48:'st_ignore',50:'st_ignore',51:'ws_drop20',52:'ws_drop19'},
        {12:offset(1728),16:offset(1232),21:stack(),27:('_lab_ev_block_flags',9,'flags'),
         31:ref('descriptor',9),33:ref('update',16)})
    add('update',b['update'],{5:'st_dynamic'},{0:offset(1200)})

    w=frame('controller',sign=(64,72,128,134,150,156))
    # Stop before display configuration. Captures stay on the stack.
    # Restore registers and return the partial controller to the launch callback.
    w.extend([0xaa1603e0,*unwind(w,9,320)])
    stop(w,(13,23,177,186))
    add('controller',w,{12:'ws_arg2',21:'st_super',27:'st_alloc',30:'ev_old8',33:'st_alloc',
        36:'st_restrict',39:'ev_old8',41:'st_alloc',44:'ev_old8',47:'st_alloc',50:'ev_old8',
        53:'st_alloc',56:'ev_old8',76:'ws_arg20',81:'st_create_monitor',82:'identity',85:'ev_old8',
        90:'st_keys',91:'identity',95:'st_prefetch',96:'ws_drop23',99:'st_alloc',103:'identity',
        106:'st_info',109:'identity',112:'st_placeholder_class_set',115:'st_concurrent',
        118:'st_login',122:'st_weak',141:'st_copy',144:'st_install',162:'st_copy',165:'st_place',
        168:'st_alloc',170:'st_library_init',173:'ev_old8',174:'st_system_id',175:'identity',
        180:'st_find',181:'identity',184:'ev_old8'},
        {15:ref('app_class',8),18:('_lab_kit_init_sel',8,'add1'),25:ref('dicts',21,'st_dicts'),
         31:ref('restriction_class'),45:ref('set_class'),51:ref('semaphore_class'),
         57:ref('monitor_class',21),60:stack(),66:flags(9),70:ref('monitor',16),73:desc(),
         86:ref('store_class',21),88:ref('record_class'),97:ref('config_class'),101:ref('info_class'),
         107:ref('placeholder_class'),116:ref('login_class'),124:stack(),132:ref('installed',16),
         135:desc(),146:stack(),154:ref('placeholder',16),157:desc(),166:ref('library_class')})
    w=frame('restrict')
    w.extend([0xaa1503e0,*unwind(w,7,144)])
    stop(w,(14,16,25))
    add('restrict',w,{11:'ws_arg2',13:'ws_arg22',23:'st_super',28:'st_source',31:'st_store'},
        {17:ref('restriction_class',8),20:('_lab_kit_init_sel',8,'add1')})
    w=frame('monitor')
    add('monitor',w+unwind(w,5,112),{11:'st_x1',14:'st_events',17:'st_predicate',18:'identity',
        25:'st_array',26:'identity',30:'st_predicates',31:'ws_drop22',32:'ws_drop21',35:'st_service'},
        {7:('_lab_guard_cell',8,8),15:ref('predicate_class'),21:ref('array_class')})

    # Regular user session and unmanaged records only. Stop on any other branch.
    w=frame('installed',77)
    w[12:23]=[trap]*11
    w[34:40]=[trap]*6
    w[54:66]=[trap]*12
    add('installed',w,{7:'st_x1',24:'st_load',27:'identity',28:'identity',30:'st_domain',
        31:'identity',41:'identity',42:'identity',44:'st_restricted',48:'st_always',
        50:'ws_drop23',66:'ws_drop23',68:'ws_drop22',69:'ws_drop21',70:'ws_drop20',71:'ws_drop19'})
    w=frame('placeholder',52)
    w[16:22]=[trap]*6
    add('placeholder',w,{7:'st_x1',9:'identity',10:'identity',12:'st_domain',13:'identity',23:'st_load',
        26:'identity',27:'identity',29:'st_restricted',33:'st_always',35:'ws_drop23',39:'ws_drop23',
        41:'ws_drop22',44:'ws_drop21',45:'ws_drop20',46:'ws_drop19'})
    add('lookup',frame('lookup',22),{6:'ws_arg2',9:'st_lock',12:'st_locked',13:'identity',
        15:'ws_drop20',17:'st_unlock',26:'identity'})
    add('locked',b['locked'],{1:'st_dictionary'})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_CONTROLLER').replace('restore_ranges','controller_ranges')


def lines():
    return ['LIBKERNEL SB status 16 domain registrations, 4 monitor callbacks, 8 media updates',
            'LIBKERNEL SB entities 8 sessions, 8 cache hits, 8 resolved misses, 8 unknown',
            'LIBKERNEL SB controller 4 providers shared, 4 monitor configurations, 4 library loads',
            'LIBKERNEL SB filters 16 installed, 16 placeholder, 12 accepted per list, 16 locked lookups']


def continuation(cache,entry,result):
    result['launch_callback'].update(stop=98,status_stop=378,status_return=True,
        controller_stop=187,restriction_stop=32,monitor_stop=36,domains=[6,7,1,15],
        services='local guest objects',applications='unmanaged test records',
        controller_next=dict(owner='FBDisplayManager',selector='mainConfiguration',executed=False),
        next=dict(owner='SBSceneHostingExternalSettingsModifierServiceSingleton',
                  selector='startService',executed=False))


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        if (base,n)!=(address,size): return data
        return bytes([data[0]^1])+data[1:]
    for key,(address,size,_) in report['controller'].items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Controller source '+key,'Unexpected Controller control failure '+str(exc))
            else: raise AssertionError('Accepted changed Controller input '+key)
    print('PASS',len(report['controller']),'altered Controller ranges rejected')
