"""Pinned 24A446 workspace, scene and window execution paths."""
from inventory import audit
from entry_model import resolve, export, page
from frameworks import need
from startup_source import read_source
import restore_model

PINS={
    'setup':(51,'64cdad98a70838b801364fb6080c930832fd85b77bfd5c56dc682d0107994492'),
    'make':(22,'6eb93dd8e60b8b960f1f0e198b2e6eb5303b149a20a6983356ca188cf3661c04'),
    'oi':(33,'3d21450e02c9d63c1032f4f55cdbbbe388c30689549e344d5df5be8f72be3812'),
    'queue':(3,'e4c09d62783a27ccc165e6ff157ee9cf645c141567064c7956da0d1d2bae7b4c'),
    'delegate':(2,'dfb556a413c8bda5332942d0202e8d5f1e52f45158aec3676294cf11ad5909cb'),
    'getqueue':(2,'bd237e5d99f6462770946dd64c9d5273577f92aeb78154ba485fef49e0d73851'),
    'monitor':(2,'04d63990d737e9b1c54f43eb89304f2b27873d85e0b71a0f00dd4109dbb6e578'),
    'endpoint':(2,'072f928a7f1ee2ecfa82df827bf7a553567eb019a7ad060c3d2621a05b30b1b7'),
    'ws':(66,'e08821bc0b2de97f0f28e82b7fe79434812692f36176d4db4c6f2557b7cc822c'),
    'winit':(80,'216714206356925b2b0ea2efa0cc9e02a063b1b3c719e734302e81116eaf1ad2'),
    'makeid':(52,'5c1887d92623f33c61f0f2610004a1c15e6a58372b95f6df8f27a7fe2a697406'),
    'idvalid':(4,'73b12120ffc4452a05459df9febef06e3dce022abc4a8baf45a65bfbef55423f'),
    'identifier':(2,'19647f57f48e23c8730ecfc85bdce80bf67ce4eae56e82f97661432fa2018025'),
    'newdef':(10,'c28563e909c2512874a1ada8afc36b12b9b7f619257f8731865de6270fb3cfdc'),
    'valid':(23,'12225514109ad6e423157303baaf63e7d59407b59de52a4bd372fa8bedf2ed07'),
    'scene':(78,'5c84a229223387270c1685174897570302d51456610e64f9a64f26cd835b90f4'),
    'win':(24,'9ff4585730ddb556b3871cbeb9e0d2ec76acee47d338c5af5d277e761bbd49a3'),
    'visible':(22,'c156b9a63ceb01648e6cc8b35d198ea41dedb7af0e2fd1f5f0f4c67dd635e4b4'),
    'front':(39,'d43a2bcb7d1910d0405fb835002cd1f6ff2bec9311f3a4a57cfcc2c763eac0ad'),
    'identity':(2,'19647f57f48e23c8730ecfc85bdce80bf67ce4eae56e82f97661432fa2018025'),
    'setIdentity':(2,'68205ec7408078820fe3f268e83b50bae7375055766a8a6f65300b6cde702cd4'),
    'clientIdentity':(2,'dfb556a413c8bda5332942d0202e8d5f1e52f45158aec3676294cf11ad5909cb'),
    'setClientIdentity':(2,'628732b0e15906f75e97990b012213a4f6730d8e6403760b62fae7fd19dfa3ce'),
    'specification':(2,'bd237e5d99f6462770946dd64c9d5273577f92aeb78154ba485fef49e0d73851'),
    'setSpecification':(2,'aaca2004534507b29c4d0e832d5d01c292751851e6466b14840bac3f0103d68f'),
}

FBS='/System/Library/PrivateFrameworks/FrontBoardServices.framework/FrontBoardServices'
UI='/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore'


def inspect(lab,report):
    s=read_source(lab,PINS,'Workspace')
    def follow(pc): return resolve(s.cache,pc,s.u(pc))
    def cls(n): return export(s.cache,UI if n.startswith('UI') else FBS,'_OBJC_CLASS_$_'+n)
    def meta(c,n): return s.method(s.ptr(c),n)
    code,method=s.code,s.method
    setup=report['uikit']['setup'][0]
    code('setup',setup+259*4)
    options=s.named(setup+266*4,'FBSWorkspaceInitializationOptions')
    for i,n in [(269,'optionsWithDelegate:'),(273,'_systemAnimationFenceExemptQueue'),(278,'setCallOutQueue:')]:
        s.selector(setup+i*4,n)
    need(s.ptr(page(setup+138*4,s.u(setup+138*4))+2200)==cls('UIApplication'),'Queue owner')
    code('make',meta(options,'optionsWithDelegate:'))
    code('oi',method(options,'_initWithDelegate:'))
    for key,sel in [('queue','setCallOutQueue:'),('delegate','delegate'),('getqueue','callOutQueue'),
                    ('monitor','isEndpointMonitoringEnabled'),('endpoint','isDefaultShellEndpointEnabled')]:
        code(key,method(options,sel))
    ws=code('ws',follow(setup+280*4))
    need(ws==export(s.cache,FBS,'_FBSWorkspaceInitialize'),'Workspace call')
    owner=s.named(ws+17*4,'FBSWorkspace')
    s.named(ws+21*4,'FBSWorkspaceCoupler')
    s.selector(ws+29*4,'_initWithCoupler:options:')
    init=code('winit',method(owner,'_initWithCoupler:options:'))
    s.selector(init+72*4,'callOutQueue')
    need(s.string(s.ptr(s.pair(init+61*4)+16))=='com.apple.frontboardservices.workspace','Queue label')
    identity=cls('FBSSceneIdentity')
    definition=cls('FBSSceneDefinition')
    code('makeid',meta(identity,'identityForIdentifier:workspaceIdentifier:internalWorkspaceIdentifier:'))
    code('idvalid',method(identity,'isValid'))
    code('identifier',method(identity,'identifier'))
    code('newdef',meta(definition,'definition'))
    code('valid',method(definition,'isValid'))
    for k in ('identity','clientIdentity','specification'):
        key='set'+k[0].upper()+k[1:]
        code(k,method(definition,k))
        code(key,method(definition,key+':'))
    scene,window=cls('UIWindowScene'),cls('UIWindow')
    sc=code('scene',method(scene,'initWithSession:connectionOptions:'))
    for i,n in [(14,'UIWindowScene'),(40,'_UISceneLifecycleMultiplexer'),
                (55,'_UIContextBinderSubstrate'),(67,'_UIContextBinder')]: s.named(sc+4*i,n)
    need(s.u(s.pair(sc+72*4,4))==352 and s.u(s.pair(setup+298*4,4))==176,'Scene offsets')
    for c,n in [(options,32),(owner,74),(identity,32),(definition,32),(scene,520),(window,928)]:
        need(s.u(s.ro(c)+8)==n,'Workspace object size')
    wi=code('win',method(window,'initWithWindowScene:'))
    for i,n in [(8,'_coordinateSpace'),(11,'bounds'),(15,'_initWithFrame:debugName:windowScene:')]:
        s.selector(wi+i*4,n)
    vis=code('visible',method(window,'makeKeyAndVisible'))
    s.selector(vis+21*4,'_mainQueue_makeKeyAndVisible')
    front=code('front',method(window,'_mainQueue_makeKeyAndVisible'))
    for i,n in [(6,'isHidden'),(9,'_orderFrontWithoutMakingKey'),(34,'makeKeyWindow')]:
        s.selector(front+i*4,n)
    need(set(s.ranges)==set(PINS),'Workspace sources')
    return s.ranges,s.words

def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['workspace'],'Changed Workspace inputs')
    base=arch=='baseline'
    nop=0xd503201f
    def frame(k,ret,start=0,end=None,pac=0):
        w=list(b[k][start:end])
        if base:
            need(w[pac]==0xd503237f and w[ret] in (0xd65f0fff,0xd50323ff),'Workspace frame '+k)
            w[pac]=nop
            w[ret]=nop if w[ret]==0xd50323ff else 0xd65f03c0
        return w
    def add(name,words,calls,refs=None):
        parts['_lab_'+name]=(words,{i:v if v.startswith('_') else '_lab_'+v for i,v in calls.items()},refs or {})
    trap=0xd4200000
    # Splice the next contiguous block before the existing unwind and rebase
    # the two dispatch_once slow paths. x27 and x28 span the new block.
    w,calls,refs=parts['_lab_kit_setup']
    need(len(w)==280 and w[259]==0xaa1703e0,'Event setup boundary')
    w=w[:259]+list(b['setup'])+[0x94000000]+w[260:]
    for bindings in (calls,refs):
        for k in sorted([i for i in bindings if i>=268],reverse=True):
            bindings[k+51]=bindings.pop(k)
    for branch,slow,dest in [(27,319,28),(215,325,216)]:
        w[branch]=0x54000001|((slow-branch)<<5)
        w[slow+5]=0x14000000|((dest-slow-5)&0x3ffffff)
    refs.update({138:('_lab_ws_app_class',28,'ws_fence'),252:('_lab_ev_app',27,'ws_app'),
                 266:('_lab_ws_option_class',8,0),298:('_lab_ev_bits_offset',9,'offset')})
    for i,fn in {265:'ws_trace',269:'ws_make',270:'identity',273:'ws_fence',274:'identity',278:'ws_queue',
                 280:'ws_start',281:'identity',284:'ev_old8',290:'ws_trace',296:'ws_trace',309:'ws_trace',
                 310:'ws_done'}.items(): calls[i]='_lab_'+fn
    parts['_lab_kit_setup']=(w,calls,refs)

    add('ws_make',frame('make',17),{6:'ws_arg2',9:'ws_alloc',11:'ws_oi',13:'ws_drop20',21:'identity'},
        {4:('_lab_ws_option_class',8,19)})
    add('ws_oi',frame('oi',32)+[trap],{9:'ws_arg20',18:'ws_super',23:'ws_strong',26:'ws_drop19'},
        {12:('_lab_ws_option_class',8,8),15:('_lab_kit_init_sel',8,'add1')})
    add('ws_queue',b['queue'],{2:'ws_strong'})
    for k in ('delegate','getqueue','endpoint','monitor','identifier','idvalid','identity',
              'specification','clientIdentity'): add('ws_'+k,b[k],{})
    add('ws_start',frame('ws',61)+[trap]*4,
        {6:'identity',10:'ws_lock',19:'ws_alloc',23:'ws_couple',24:'identity',29:'ws_init',31:'ws_drop21',
         33:'ws_domain',34:'identity',36:'ws_list',37:'identity',42:'ws_contains',44:'ws_drop22',
         45:'ws_drop21',48:'ws_launch',50:'identity',53:'ws_unlock',55:'ws_drop19',65:'identity'},
        {8:('_lab_ws_mutex',0,None),11:('_lab_ws_started',8,'ws_once'),17:('_lab_ws_owner',24,'ws_owner'),
         21:('_lab_ws_coupler',8,0),39:('_lab_ws_launch_id',8,None),51:('_lab_ws_mutex',0,None)})
    # The original initializer installs the delegate, scene dictionary and
    # both queues. The guest supplies the rest of the service connection.
    def unwind(k,last,size):
        return [*[op|0x400000 for op in reversed(b[k][2:last])],
                0x910003ff|(size<<10),0xd65f03c0 if base else 0xd65f0fff]
    w=list(b['winit'])
    if base: w[0]=nop
    w[79]=0xaa1503e0 # mov x0, x21
    w.extend(unwind('winit',7,112))
    for i in (16,24,26,32,41,75):
        w[i]=(w[i]&~0xffffe0)|((len(w)-i)<<5)
    w.append(trap)
    add('ws_init',w,{11:'ws_arg2',13:'ws_arg19',15:'ws_arg23',20:'identity',23:'ws_kind',
        25:'ws_drop19',28:'ws_delegate',29:'identity',31:'ws_drop23',39:'ws_super',43:'ws_delegate',
        44:'identity',47:'ev_old8',50:'ws_alloc',53:'ev_old8',58:'ws_quality',59:'identity',65:'ws_serial',
        66:'identity',69:'ev_old8',70:'ws_drop23',72:'ws_getqueue',73:'identity',76:'ws_arg22'},
        {18:('_lab_ws_coupler',8,0),33:('_lab_ws_owner',8,8),36:('_lab_kit_init_sel',8,'add1'),
         48:('_lab_ws_dict_class',8,0),54:('_lab_ws_queue_class',24,22),56:('_lab_ws_client',25,0),
         61:('_lab_ws_label',2,None)})
    add('ws_makeid',frame('makeid',47),{10:'ws_arg4',12:'ws_arg22',14:'ws_arg21',17:'ws_alloc',
        20:'identity',22:'ws_drop21',25:'ev_old8',27:'identity',29:'ws_drop22',32:'ev_old8',
        34:'identity',36:'ws_drop19',39:'ev_old8',51:'identity'})
    add('ws_newdef',frame('newdef',5),{3:'ws_alloc',9:'identity'})
    for k in ('setIdentity','setClientIdentity','setSpecification'): add('ws_'+k,b[k],{1:'ws_property'})
    w=frame('valid',14)
    if base: w[22]=0xd65f03c0
    add('ws_valid',w,{6:'ws_is_id',9:'ws_is_client',18:'ws_is_spec'})

    w=list(b['scene'])
    if base: w[0]=nop
    w.extend([0xaa1403e0,*unwind('scene',8,128)])
    for i in (24,61): w[i]=(w[i]&~0xffffe0)|((len(w)-i)<<5)
    w.append(trap)
    add('ws_scene',w,{12:'ws_arg3',22:'ws_scene_super',26:'ws_spec',27:'identity',30:'ws_fb',
        31:'identity',33:'ws_settings',34:'identity',36:'ws_ui',38:'ws_drop25',43:'ws_settings',
        44:'identity',46:'ws_reasons',49:'ws_configure',50:'ws_drop26',53:'ws_substrate',57:'identity',
        60:'ws_subclass',63:'ws_alloc',65:'ws_bind_scene',69:'ws_alloc',71:'ws_bind_surface',77:'ev_old9'},
        {14:('_lab_ws_scene_class',8,8),17:('_lab_ws_init_name',8,'add1'),40:('_lab_ev_mux_owner',8,25),
         55:('_lab_ws_substrate_class',8,0),67:('_lab_ws_binder_class',8,0),72:('_lab_ws_binder_offset',8,'ws_offset')})
    add('ws_win',frame('win',23),{6:'ws_arg2',8:'ws_space',9:'identity',11:'ws_bounds',15:'ws_frame',
                                17:'ws_drop20',18:'ws_drop21'})
    add('ws_visible',frame('visible',17)+[trap],{8:'ws_sdk',10:'ws_main',21:'ws_front'})
    w=frame('front',30)
    if base: w[38]=0xd65f03c0
    add('ws_front',w,{6:'ws_hidden',9:'ws_show',13:'ws_order',16:'ws_evaluator',17:'identity',
                       19:'ws_current',20:'identity',22:'ws_drop21',23:'ws_drop20',34:'ws_key'},
        {14:('_lab_ws_evaluator_class',0,None)})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_WORKSPACE').replace('restore_ranges','workspace_ranges')


def lines():
    return ['LIBKERNEL SB workspace 4 delegates, 4 queues, 4 scene definitions, 4 incomplete rejected',
            'LIBKERNEL SB window 4 scenes, 4 key windows, 8 events, 2 queued frames']


def continuation(cache,entry,result):
    ui=result['uikit']
    ui.update(setup_stop=310,workspace=True)
    for site in ui['later_sites']:
        if site['word']==280: site['executed']=True
    result['application'].update(display='guest software renderer on MiniIOMobileFramebuffer',
        scene='guest session, UIWindowScene initializer through word 77',home_screen=False)
    result['next_call']=dict(scope='setup',word=310,executed=False)


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        if (base,n)!=(address,size): return data
        return bytes([data[0]^1])+data[1:]
    for key,(address,size,_) in report['workspace'].items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Workspace source '+key,'Unexpected Workspace control failure '+str(exc))
            else: raise AssertionError('Accepted changed Workspace input '+key)
    print('PASS',len(report['workspace']),'altered Workspace ranges rejected')


def stage_display(lab,staged):
    """Use the local hakios qemu-init IOKit transport without its sample painter."""
    import hashlib
    source=(lab/'hakios/tools/qemu-init/iokit.c').read_bytes()
    need(hashlib.sha256(source).hexdigest()=='da1ec88ed610abaf718bbb497150fb7b20053a2c55206721ed5c4cc7f94bade1',
         'Review changed qemu-init display ABI')
    s=source.decode()
    text=s[:s.index('/* a request whose one argument')]+s[s.index('/* ---- draw:'):s.index('/* a picture: rings')]
    # abi.h already includes the platform Mach message definitions.
    text=text.replace('MACH','WINDOW_MACH')
    (staged/'display_transport.h').write_text(text+'\n')
