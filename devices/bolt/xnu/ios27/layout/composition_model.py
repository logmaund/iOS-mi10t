"""Pinned UIKit launch, orientation and QuartzCore operations for 24A446."""
from inventory import audit
from frameworks import need
from startup_source import read_source
from entry_model import export
import restore_model

PINS={
    'launch':(63,'97539c6294e2786f778da473841c42ac131cc840d955174585d0fa407a514d63'),
    'arb':(30,'4cf5d64c0aeadf69b9970b4ad6220c960834c4e5fb98d860d7bcaac857a1f32b'),
    'shared':(21,'445ffb3cf4f1a1d62fe1815338a23e9de3e53dfcf29a19f5c0bc4eec0a652d12'),
    'setter':(23,'c5b31ff503345d6d2d75c1b79baae7b445b5954aa3719e3e0c243a0131828c08'),
    'delegate':(5,'3a7c64ff3fa857846dee3afc878f82b1bd95238f4172e16e06ee6aa4181b6f2f'),
    'did':(27,'3cf025508591e113f294b4e165fd7b71f281a95b41048e8cd1f17019f243a88d'),
    'status':(40,'bff0cfac6f7276a82b412ec11ff4ac2d6cd12f19fd7ee42656330c25a2249107'),
    'orient':(39,'8a481c160b5ac0a2f2908800fda926c03817cf419a3e5084b015acb715758dbc'),
    'screen':(3,'07098eb3f0d6c1fd794e551ff524cad61bb29c8b3b7c0159833097acdf9b7197'),
    'fbs':(3,'069d71f6055e78aa41918a3ce02c9a0d12152318a3600e30c0e4fff77993862c'),
    'rotation':(25,'8568bc949d4b69f363985f45a1020f57244613dd1d4a64a2feb7a5e86f9860b0'),
    'begin':(17,'b269219b69faec7cd0a827346b0d3caf492076d4392a2fe8d9c097816cba4108'),
    'commit':(54,'5e118b83be3b5755b90fe7d34c64d7e1c83b3b5ab26fb38a0c4f633156d61641'),
    'add':(74,'e312d2270a8010e30402572df810d7c8b92d23650f03bc4fa13e755b3e040acd'),
    'alpha':(24,'0d8ae8715208ce0cad790595b94350d987580c5a362bdccbccbf76589c609404'),
    'position':(23,'fae9ddccac9d032fce8b08784f105ef1a4485692957c54eafcf6385e37059b3d'),
    'bounds':(44,'f511a831d00a8dc899386a745697f1e485082bdab66da2598174a44cebd7398e'),
    'hidden':(8,'d58147a138dd0f5f65514824f76355b7896a38c3185f63c55ddbee10c50f520b'),
}

UI='/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore'
CA='/System/Library/Frameworks/QuartzCore.framework/QuartzCore'


def inspect(lab,report):
    s=read_source(lab,PINS,'Composition')
    def cls(image,name): return export(s.cache,image,'_OBJC_CLASS_$_'+name)
    def meta(x,name): return s.method(s.ptr(x),name)
    code,m=s.code,s.method
    setup=report['uikit']['setup'][0]
    code('launch',setup+310*4)
    keyboard=s.named(setup+311*4,'UIKeyboardSceneDelegate')
    s.selector(setup+315*4,'automaticKeyboardArbiterClient')
    s.selector(setup+351*4,'setDelegate:')
    arb=code('arb',meta(keyboard,'automaticKeyboardArbiterClient'))
    s.named(arb+16,'UIKeyboard')
    shared=s.named(arb+32,'_UIKeyboardArbiterClient')
    code('shared',meta(shared,'automaticSharedArbiterClient'))
    s.named(arb+76,'_UIRemoteKeyboards')
    app=cls(UI,'UIApplication')
    setter=code('setter',m(app,'setDelegate:'))
    getter=code('delegate',m(app,'delegate'))
    need(s.u(s.pair(setter+28,4))==s.u(s.pair(getter,4))==16,'Delegate ivar')
    sb=s.named(report['uikit']['extra'][0],'SpringBoard')
    did=code('did',m(sb,'applicationDidFinishLaunching:'))
    name='_startSystemStatusServerPreApplicationController'
    s.selector(did+26*4,name)
    status=code('status',m(sb,name))
    for i,n in [(11,'STStatusServer'),(20,'STDynamicActivityAttributionManager'),
                (29,'STDynamicActivityAttributionMonitor')]:
        s.named(status+i*4,n)
    need([s.u(s.pair(status+i*4,4)) for i in (14,23,34)]==[1728,1736,1192],'Status ivars')
    scene=cls(UI,'UIWindowScene')
    init=report['workspace']['scene'][0]
    code('orient',init+78*4)
    need(s.u(s.pair(init+86*4,4))==s.u(s.pair(init+96*4,4))==456,'Metrics ivar')
    for i,key,n in [(93,'screen','_UISceneScreenBasedMetricsCalculator'),
                    (103,'fbs','_UIScenefbsSceneBasedMetricsCalculator')]:
        owner=s.ptr(s.pair(init+i*4))
        need(s.string(s.ptr(s.ro(owner)+24))==n,'Metrics class')
        code(key,m(owner,'_setScene:'))
    code('rotation',m(scene,'_interfaceOrientation'))
    layer,tx=cls(CA,'CALayer'),cls(CA,'CATransaction')
    for key in ('begin','commit'): code(key,s.target(meta(tx,key)))
    for key,name in [('add','addSublayer:'),('alpha','setOpacity:'),('position','setPosition:'),
                     ('bounds','setBounds:'),('hidden','setHidden:')]:
        code(key,m(layer,name))
    need(set(s.ranges)==set(PINS),'Incomplete composition inputs')
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['composition'],'Composition inventory')
    base=arch=='baseline'
    nop,trap=0xd503201f,0xd4200000
    ret=0xd65f03c0 if base else 0xd65f0fff
    def frame(key,*ends,pac=0):
        w=list(b[key])
        if base:
            need(w[pac]==0xd503237f,'Prologue '+key)
            w[pac]=nop
            for i in ends:
                need(w[i] in (0xd65f0fff,0xd50323ff),'Epilogue '+key)
                w[i]=nop if w[i]==0xd50323ff else ret
        return w
    def add(key,w,calls,refs=None):
        parts['_lab_ca_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})
    def redirect(w,i,to): w[i]=(w[i]&~0xffffe0)|((to-i)<<5)
    def unwind(w,last,size):
        return [*[op|0x400000 for op in reversed(w[2:last])],0x910003ff|(size<<10),ret]

    # The principal and delegate names are both SpringBoard. Keep only
    # UIKit's explicit-name, UIApplication-subclass path in this experiment.
    w,calls,refs=parts['_lab_kit_setup']
    need(len(w)==331 and calls[310]=='_lab_ws_done','Workspace boundary')
    w=w[:310]+list(b['launch'])+w[310:]
    for table in (calls,refs):
        for i in sorted([i for i in table if i>=310],reverse=True): table[i+63]=table.pop(i)
    for branch,slow,dest in [(27,382,28),(215,388,216)]:
        w[branch]=0x54000001|((slow-branch)<<5)
        w[slow+5]=0x14000000|((dest-slow-5)&0x3ffffff)
    w[323:339]=[trap]*16
    w[353:366]=[trap]*13
    redirect(w,342,353)
    refs.update({138:('_lab_ws_app_class',28,'ca_app_class'),252:('_lab_ev_app',27,'ca_app'),
                 311:('_lab_ca_keyboard_scene',19,'ca_keyboard_scene'),318:('_lab_ca_activity',8,0)})
    for i,fn in {310:'ca_observe',313:'identity',315:'ca_arb',317:'ca_keyboard_ready',320:'ca_activity_init',
                 340:'ca_resolve',344:'identity',347:'ca_subclass',351:'ca_setter',366:'ws_drop19',
                 372:'ca_ready'}.items(): calls[i]='_lab_'+fn
    parts['_lab_kit_setup']=(w,calls,refs)
    add('arb',frame('arb',25),{6:'ca_oop',10:'ca_shared',11:'identity',14:'ca_autofill',
        17:'ca_process',21:'ca_remote',22:'identity',29:'identity'},
        {4:('_lab_ca_keyboard',19,'ca_keyboard'),8:('_lab_ca_arbiter',8,0),19:('_lab_ca_remotes',8,0)})
    add('shared',frame('shared',19,pac=10),{9:'identity',17:'ca_once'},
        {0:('_lab_ca_token',8,8),4:('_lab_ca_client',8,0),13:('_lab_ca_token',0,None),
         15:('_lab_ca_block',1,None)})
    w=frame('setter')
    redirect(w,13,23)
    add('setter',w+unwind(w,4,48),{6:'ws_arg2',20:'ca_clear'},
        {7:('_lab_ca_delegate_offset',8,'ca_offset20'),15:('_lab_ca_assoc',1,None)})
    add('delegate',b['delegate'],{},{0:('_lab_ca_delegate_offset',8,'offset')})
    w=frame('did')
    # The prefix ends on return from the status-server helper. Balance
    # its 528-byte locals and the pre-indexed 112-byte save area.
    w.extend([0x910843ff,*[op|0x400000 for op in reversed(w[2:8])],0x6cc723e9,ret])
    add('did',w,{16:'ws_arg2',24:'ca_launch_trace',26:'ca_status'},{12:('_lab_guard_cell',8,8)})
    w=frame('status')
    add('status',w+unwind(w,9,304),{13:'ca_new',19:'ev_old8',22:'ca_new',28:'ev_old8',
        31:'ca_new',33:'ca_monitor',39:'ev_old9'},
        {11:('_lab_ca_server',8,0),14:('_lab_ca_server_offset',8,'ca_offset25'),
         20:('_lab_ca_manager',8,0),23:('_lab_ca_manager_offset',8,'offset'),
         29:('_lab_ca_monitor_class',8,0),34:('_lab_ca_monitor_offset',8,'ca_offset26')})

    w,calls,refs=parts['_lab_ws_scene']
    w=w[:78]+list(b['orient'])+w[78:]
    for i in (24,61): redirect(w,i,len(w)-1)
    for i,fn in {80:'ws_settings',81:'identity',83:'ca_mode',85:'ws_drop26',102:'ca_receives',
                 110:'ca_metrics',113:'ev_old8',116:'ca_attach'}.items(): calls[i]='_lab_'+fn
    refs.update({86:('_lab_ca_metrics_offset',8,'offset'),96:('_lab_ca_metrics_offset',8,'offset'),
                 93:('_lab_ca_screen_class',8,None),103:('_lab_ca_fbs_class',8,None),
                 105:('_lab_ca_screen_class',9,None)})
    parts['_lab_ws_scene']=(w,calls,refs)
    for k in ('screen','fbs'): add(k,b[k],{2:'ca_scene_store'})
    add('rotation',frame('rotation',23,pac=2),{7:'ca_device',10:'ca_client_settings',11:'identity',
         14:'ca_server_settings',15:'identity',17:'ca_orientation',19:'ws_drop19'})

    # Bind each transaction TLS lookup to the single guest UI thread.
    # Keep the original nesting counter, addSublayer lock and property ABI.
    w=frame('begin',8,pac=3)
    w[0]=nop
    add('begin',w,{6:'ca_unexpected',15:'ca_push'},{0:('_lab_ca_current',8,0)})
    w=frame('commit',48)
    w[6]=nop
    w[18:44]=[trap]*26
    add('commit',w,{51:'ca_flush',52:'ca_pending'},{6:('_lab_ca_current',8,19)})
    w=frame('add',64,73)
    w[11]=w[34]=nop
    w[14:22]=[trap]*8
    w[26:34]=[trap]*8
    add('add',w,{37:'ca_unexpected',46:'ca_unexpected',53:'ca_lock',58:'ca_append',68:'ca_unlock'},
        {34:('_lab_ca_current',8,21),51:('_lab_ca_mutex',0,None)})
    for key,retidx,site,first,second in [('bounds',42,32,6,34),('position',21,12,4,14),('alpha',22,13,4,15)]:
        w=frame(key,retidx)
        calls={site:'ca_store_'+key,retidx+1:'ca_unexpected'}
        if key=='bounds': calls[14]='ca_unexpected'
        add(key,w,calls,{first:('_lab_guard_cell',8,8),second:('_lab_guard_cell',9,9)})
    add('hidden',b['hidden'],{7:'ca_store_hidden'})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_COMPOSITION').replace('restore_ranges','composition_ranges')


def lines():
    return ['LIBKERNEL SB delegate 4 self assignments, 4 launch prefixes, 12 status objects',
            'LIBKERNEL SB keyboard 2 automatic, 2 remote, 1 shared initialization',
            'LIBKERNEL SB orientation 2 screen, 2 scene, 4 rotations, 2 landscape',
            'LIBKERNEL SB composition 8 transactions, 24 sublayers, 8 commits']


def continuation(cache,entry,result):
    result['uikit'].update(setup_stop=373,keyboard='local arbiter and remote clients',delegate='SpringBoard')
    result['application'].update(scene='UIWindowScene through word 116, local orientation settings',
        display='QuartzCore model layer paths and guest software composition',home_screen=False)
    result['launch_callback']=dict(selector='applicationDidFinishLaunching:',stop=27,status_stop=40)
    result['next_call']=dict(scope='setup',word=373,executed=False)


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        if (base,n)!=(address,size): return data
        return bytes([data[0]^1])+data[1:]
    for key,(address,size,_) in report['composition'].items():
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Composition source '+key,'Unexpected Composition control failure '+str(exc))
            else: raise AssertionError('Accepted changed Composition input '+key)
    print('PASS',len(report['composition']),'altered Composition ranges rejected')
