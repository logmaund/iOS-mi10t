"""24A446 defaults, recovery decision, thermal and backlight initialization."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'launch':(206,'8a66b3abe7fe4271f979ef5dd06493f2b618fd9ce6b5bf8ab6c79e74c092bea4'),
    'external':(17,'4d33ce8ef9ad42157eb42e39f47d997a37852782ad88e232d6f35e2ef5131395'),
    'external_once':(5,'89cc58625b7598c465f927d53ac8909457969582ebc0a5ea8656d1a4f4e96255'),
    'external_new':(15,'fbc090555cceee0aa666c0a778857da858f6e28742a855acf718590b498347fd'),
    'shared':(17,'d9d5bbbb428013d01fcc7aacf5e562f1223d599066fbfbda5bed54fa56f66843'),
    'shared_once':(5,'8b7b9ea62332335ff287b0a2dff4f2044637bd75c926c8a2a1972b3d30799ac9'),
    'shared_new':(15,'c815a2c6d25895a0eb14f3f459110f3cf44c2637e7e45c554f5fd2c654012622'),
    'controller':(34,'e2346aa26deefbfa24e2ca610b498081a17459141713762b20931ff5e27b8234'),
    'required':(15,'ce5e216ba39e4e044a7eb4f9fa6734f090585b31df8fea063c9d2f08cf4eedf6'),
    'thermal':(65,'bd4d2423885caed0f4139d253c8d35d4466b1c96d4c084f26becc02f31205f3c'),
    'light':(20,'1c5120a12df0f7e83e27dc590a53b5a98c5d81bba27bb44b98e4bf45998fc005'),
    'configure':(45,'70c9c01f953addbafea49062901483e9ced8802e353d8767930846b549eb3ce3'),
    'temperature':(42,'bb312873d732fb07dffd7fc755beacf6eb8320b00d346c361e1d8986cb16fa56'),
    'temperature_new':(21,'46e3239a1c939f38e0d1c70b2426be83bdc9b775b825e2a7a325531f6de4f0e5'),
    'security':(42,'0276fadebc762ff67bcbe50ad3382ac5c08538b802511655c0911c03d7a045a5'),
    'security_new':(21,'379378b95df20977c2a6a2d543eeccd64c386a657840d1499171a693d9df4f19'),
    'network':(42,'07566842835239600ed2af3996b7b34a7b859a864880b51b01872323b926474f'),
    'network_new':(21,'9158d7c08440ae971bc2a614e881a9eb4b79af93ae82625887f0f27c54ed7994'),
}

SELECTORS={
    'launch':{2:'localDefaults',6:'externalDefaults',38:'sharedInstance',72:'initWithMobileKeyBag:',
              102:'dataRecoveryRequired',132:'performDataRecovery',174:'initWithSceneManager:'},
    'required':{5:'state',8:'recoveryRequired'},
    'thermal':{26:'localDefaults',29:'thermalDefaults',35:'securityDefaults',41:'externalDefaults',44:'networkDefaults'},
    'light':{7:'sharedInstance',13:'initWithSystemService:idleSleepPreventionInterval:'},
    'configure':{25:'weakObjectsHashTable',32:'weakToStrongObjectsMapTable'},
}
PROVIDERS=[('temperature','thermalDefaults','SBThermalDefaults',336),
           ('security','securityDefaults','SBSecurityDefaults',264),
           ('network','networkDefaults','SBExternalWifiDefaults',56)]
OFFSETS={'launch':[(175,2024),(191,1880)]}
for key,_,_,offset in PROVIDERS:
    OFFSETS[key]=[(28,offset)]
    OFFSETS[key+'_new']=[(9,offset)]


def inspect(lab,report):
    s=read_source(lab,PINS,'Preferences')
    code,m=s.code,s.method
    did=report['composition']['did'][0]
    code('launch',did+474*4)
    defs=s.named(did+474*4,'SBDefaults')
    local=s.named(report['defaults']['ranges']['create_local'][0]+12,'SBLocalDefaults')
    need(m(s.ptr(defs),'localDefaults')==report['defaults']['ranges']['local'][0],'Local getter')
    bag=s.named(did+510*4,'SBFMobileKeyBag')
    controller=s.named(did+542*4,'SBDataRecoveryController')
    thermal=s.named(did+643*4,'SBThermalController')
    light=s.named(did+662*4,'SBBacklightCoordinator')
    s.named(did+680*4,'SBDefaultAuthenticationPolicy')
    for key,owner,sel,cls in [('external',defs,'externalDefaults','SBExternalDefaults'),
                              ('shared',bag,'sharedInstance','SBFMobileKeyBag')]:
        getter=code(key,m(s.ptr(owner),sel))
        once=code(key+'_once',s.target(getter+52))
        body=code(key+'_new',s.ptr(s.pair(once+8)+16))
        need(s.pair(getter,8)==s.pair(once) and s.pair(getter+16,8)==s.pair(body+24,8),'Singleton slots')
        obj=s.named(body+12,cls)
        if key=='external': external=obj
        else: need(obj==bag,'Shared class')
    code('controller',m(controller,'initWithMobileKeyBag:'))
    code('required',m(controller,'dataRecoveryRequired'))
    init=code('thermal',m(thermal,'initWithSceneManager:'))
    need(s.named(init+24*4,'SBDefaults')==defs,'Thermal defaults')
    light_init=code('light',m(light,'init'))
    s.named(light_init+20,'FBSystemService')
    configure=code('configure',m(light,'initWithSystemService:idleSleepPreventionInterval:'))
    s.named(configure+23*4,'NSHashTable')
    s.named(configure+30*4,'NSMapTable')
    for key,sel,cls,offset in PROVIDERS:
        getter=code(key,m(external if key=='network' else local,sel))
        body=code(key+'_new',s.pair(getter+17*4))
        provider=s.named(body+20,cls)
        need(s.u(s.ro(provider)+8)==48,'Provider size '+key)
        need(s.pair(getter+96,8)==s.pair(getter+148) and s.q(s.pair(getter+52,8))==0xc0000000,
             'Provider block '+key)
    for key,sites in SELECTORS.items():
        for i,sel in sites.items(): s.selector(s.ranges[key][0]+4*i,sel)
    for key,sites in OFFSETS.items():
        for i,value in sites:
            need(s.u(s.pair(s.ranges[key][0]+4*i,4))==value,f'Preferences offset {key} {i}')
    for owner,size in [(local,376),(external,104),(bag,64),(controller,16),(thermal,136),(light,80)]:
        need(s.u(s.ro(owner)+8)==size,'Preferences object size')
    need(set(PINS)==set(s.ranges),'Preferences inventory')
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['preferences'],'Changed preferences input')
    trap=0xd4200000
    def ref(name,reg=0,load=None): return ('_lab_pf_'+name,reg,load)
    def add(key,calls,refs=None,end=None,sign=(),begin=0,invalid=None):
        w=list(b[key])
        if invalid is not None: w[invalid:]=[trap]*(len(w)-invalid)
        if arch=='baseline' and end is not None:
            need(w[begin]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Preferences frame '+key)
            w[begin]=0xd503201f
            w[end]=0xd503201f if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=0xd503201f
        parts['_lab_pf_'+key]=(w,{i:fn if fn.startswith('_') else '_lab_'+fn for i,fn in calls.items()},refs or {})

    w,calls,refs=parts['_lab_ca_did']
    w=w[:474]+list(b['launch'])+w[474:]
    for start in (483,515,548,578,607):
        w[start+5:start+20]=[trap]*15
        for d,fn in [(0,'st_log'),(1,'identity'),(3,'st_disabled'),(20,'st_ignore'),(26,'pf_trace')]:
            calls[start+d]='_lab_'+fn
    for i,fn in {476:'send_local',478:'pf_observe_local',480:'pf_send_external',482:'pf_observe_external',
            512:'pf_shared',513:'identity',544:'pf_alloc',546:'pf_controller',576:'pf_required',
            606:'pf_requested',636:'pf_end_controller',642:'pf_trace',645:'pf_alloc',648:'pf_thermal',
            655:'ev_old9',661:'pf_trace',664:'pf_new_light',671:'ev_old9',679:'pf_trace'}.items():
        calls[i]='_lab_'+fn
    refs.update({474:('_lab_defaults_class',19,'pf_defaults'),510:ref('bag_class'),542:ref('controller_class'),
        643:ref('thermal_class'),649:ref('thermal_offset',8,'offset'),662:ref('light_class'),
        665:ref('light_offset',8,'offset')})
    parts['_lab_ca_did']=(w,calls,refs)
    ret='_objc_retainAutoreleaseReturnValue'
    claim='_objc_claimAutoreleasedReturnValue'
    for key,cls in [('external','external_class'),('shared','bag_class')]:
        token=key+'_token'
        add(key,{9:ret if key=='external' else 'identity',13:'pf_'+key+'_once'},
            {0:ref(token,8,8),4:ref(key+'_object',8,0)},15,begin=10)
        add(key+'_once',{4:'pf_once'},{0:ref(token),2:ref(key+'_block',1)})
        add(key+'_new',{5:'_objc_alloc_init' if key=='external' else 'pf_bag_new',14:'release_x1'},
            {3:ref(cls,8,0) if key=='external' else ref(cls),6:ref(key+'_object',8,'replace')},10)
    sel=('_lab_kit_init_sel',8,'add1')
    add('controller',{9:'ws_arg19',18:'pf_super',23:'st_store',24:'st_ignore'},
        {12:ref('controller_class',8),15:sel},30,invalid=31)
    add('required',{5:'pf_state',6:'identity',8:'pf_recovery',10:'st_ignore'},end=14)
    add('thermal',{9:'ws_arg21',18:'pf_super',23:'st_store',26:'send_local',27:claim,29:'pf_temperature',
        30:claim,33:'ev_old8',35:'pf_security',36:claim,39:'ev_old8',41:'pf_send_external',42:claim,
        44:'pf_network',45:claim,48:'ev_old8',53:'pf_drop22',54:'pf_drop21',55:'st_ignore'},
        {12:ref('thermal_class',8),15:sel,24:('_lab_defaults_class',22,'pf_thermal')},61,invalid=62)
    for key,_,_,_ in PROVIDERS:
        token=key+'_token'
        add(key,{32:ret,40:'_dispatch_once'},
            {7:('_lab_stack_class',16,16),13:('_lab_block_flags',9,'flags'),17:ref(key+'_new',16),
             20:('_lab_descriptor',8,None),24:ref(token,8,8),28:ref(key+'_offset',8,'offset'),
             37:ref(token)},36,(11,19))
        add(key+'_new',{7:'_objc_alloc_init',20:'release_x1'},
            {5:ref(key+'_class',8,0),9:ref(key+'_offset',9,'offset')},16)
    add('light',{7:'pf_system',8:'identity',13:'pf_configure',15:'st_ignore'},{5:ref('system_class')},19)
    add('configure',{8:'ws_arg2',16:'pf_super',21:'pf_weak',25:'pf_hash',26:'identity',29:'ev_old8',
        32:'pf_map',33:'identity',36:'ev_old8',38:'st_ignore'},
        {10:ref('light_class',8),13:sel,23:ref('hash_class'),30:ref('map_class')},44)
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_PREFERENCES').replace('restore_ranges','preferences_ranges')


def lines():
    return ['LIBKERNEL SB preferences 8 local and 8 external sends, 1 external allocation, 3 lazy children reused',
            'LIBKERNEL SB recovery 4 state reads, 2 skips, 2 requests observed in guest only',
            'LIBKERNEL SB thermal 4 scene bindings, network thermal security, 3 sentinel fields',
            'LIBKERNEL SB backlight 4 service bindings, 1 second interval, 4 weak tables and maps']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['defaults']=dict(block.pop('next'),executed=True,external='externalDefaults',external_call=480)
    block.update(stop=680,recovery=dict(word=542,executed=True,backend='synthetic states',device_action=False),
        thermal=dict(word=643,executed=True,slot=2024),backlight=dict(word=662,executed=True,slot=1880),
        next=dict(word=680,owner='SBDefaultAuthenticationPolicy',
                  selector='initWithMobileKeyBag:userSessionController:restartManager:',executed=False))



def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        return bytes([data[0]^1])+data[1:] if (base,n)==(address,size) else data
    s=read_source(lab,PINS,'Preferences')
    ranges=report['preferences']
    checks=[(a,n,'Preferences source '+key) for key,(a,n,_) in ranges.items()]
    for key,sites in SELECTORS.items():
        for i,sel in sites.items():
            stub=s.target(ranges[key][0]+4*i)
            checks.append((s.pair(stub),160,'Preferences selector '+sel))
    for key,sites in OFFSETS.items():
        for i,_ in sites:
            checks.append((s.pair(ranges[key][0]+4*i,4),4,f'Preferences offset {key} {i}'))
    # Each lazy getter and its initializer reference the same ivar cell.
    unique={}
    for address,size,expected in checks:
        unique.setdefault((address,size),expected)
    for (address,size),expected in unique.items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc: need(str(exc)==expected,'Unexpected preferences control '+str(exc))
            else: raise AssertionError('Accepted altered input '+expected)
    print('PASS',len(unique),'altered preferences inputs rejected')
