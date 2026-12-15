"""Deferred snapshot migration, restart state and scene setup in 24A446."""
from inventory import audit
from startup_source import read_source
from frameworks import need
import restore_model

PINS={
    'controller':(79,'128f92a1df27650ce2fc29853bc1e46ca19ea0ef937302ab8412bb0fad9ed197'),
    'launch':(95,'f8509654da646c15df2836948b4ad356c086a090ab402d25c393091f3e9cb69c'),
    'system':(83,'b59c16fc6a19434d1531565b725ca0835660cb7aebe684e2972c5d087ebcc7be'),
    'legacy':(76,'d3fdb9a80ef7fdf6e58c905a5d738b2c1d02442da402a54e980c48d418d5a5f5'),
    'apps':(21,'0180f66305ee3b574093a71fe7bedd2be176066b89bca04ecd4533f266389199'),
    'flush':(33,'4a6027039dbc8e32be81217db904d0c9d2bc95fceabf3b08d52d936b5d43c2da'),
    'predicate':(3,'2aa2bae964f8c71a4619cc93c03ede089fd884c33b560811bec5e90059da2b2b'),
    'full':(521,'b73ff62e71ca5b76d074bd96cdfa7427dc1f32eb64c0b68a26d9bfc13dde33a5'),
    'observe':(49,'78dae31bc88eb5bec9abc32a79217753240173bfb0c2b5d33e40e466e70593b0'),
    'manager':(39,'40c74da24cabe6cfe498ba64bac0c0eb9f9c653ac9bdccd37e2c6e6110390e9e'),
    'bind':(69,'5d4b31d345e7b5c545cb99aa73de95fa27c2c31abeed400df60a820b6b73e680'),
    'locked':(17,'07a74aabe78dd88aad5af93b6beb8b505672176998508c9659b5ce330bb485e9'),
    'coordinator':(5,'73d74fc24aa6aae53dd1fecbae406fa20c4baf42241a4cd8f5133edaf48ba19e'),
    'active':(47,'c9e5113b91a85430a3b979cdab263028cfe8fde5573c84d51687b2b970e89384'),
    'scene':(184,'9fcbe46e583cb7009930f5918a76c52c5fa8fea9bab4f1f2a1d721608c8ac43e'),
    'each':(4,'29d72f5a4c94750ff899c5cea842e20a73687f312237b26035581ec556d2ade1'),
    'face':(31,'c9432afe85ef16e4331919297d9ce08f3ba0a7beebcc53d907a1676671b44275'),
    'initialized':(2,'078ba4becdbd72e872ae0ff730955d197071ab6ad37418e7c2e1548bed4f2dbf'),
    'pending':(15,'e61eb15098f4c2437686cc25fe56eeae3ee5278aed49673a79f08f8bfd465c9e'),
    'query':(22,'03ae8c621a133e9a03c39b3e984d9f3672ff7407e35eca26705275228288156e'),
    'insert':(25,'26ab94c1408009873dd72385f09fd7b33caa5c1c11742f687ef5f4d9a3fc85a7'),
    'remove':(25,'b77dc059993d3d40b67530eb0cb13f92be8c600e89e7f48f531620ea87db40c7'),
    'transition':(14,'e7837ac05ebf8d00245f165b6de814dbccd4069e0bc9a54d9c40afd9ad1ae44b'),
    'request':(2,'f289023bfc90be5c90aa1a98a40c5b356af639e69af0399f5914b2202364955c'),
    'current':(2,'f289023bfc90be5c90aa1a98a40c5b356af639e69af0399f5914b2202364955c'),
    'added':(38,'324b48aa13fd2edfff9758959fbcd404c5a660ac39cc0aab247a44eeffd244a6'),
    'handle':(29,'8a2dc83ce8e9e3d447479ca68b60bd19990678eadeea0bf47d69127ba0b411ca'),
    'lookup':(32,'87ce88f691398b12aa76416ad3794ea1b848ab2ded06a7a7fc426f28fddb31fb'),
}

SELECTORS={
    'controller':{5:'_finishDeferredMajorVersionMigrationTasks_FlushSystemSnapshots',
                  11:'_finishDeferredMajorVersionMigrationTasks_FlushLegacySnapshots',
                  37:'performAfterFirstUnlockSinceBootUsingBlock:',53:'addObserver:'},
    'system':{29:'allApplications',50:'isSystemApplication',53:'isInternalApplication',56:'flushSnapshotsForAllScenes'},
    'legacy':{49:'flushSnapshotsForAllScenesIncludingAllLegacyImages'},
    'flush':{20:'_snapshotManifest',25:'deleteSnapshotsUsingPredicateBuilder:'},
    'predicate':{2:'setContentTypeMask:'},
    'full':{119:'removeItemAtPath:error:',178:'snapshotsForGroupID:matchingPredicate:',467:'removeItemAtPath:error:'},
    'launch':{9:'initWithWorkspaceDataSource:delegate:',49:'initWithApplicationController:',88:'initWithSceneManager:'},
    'manager':{27:'_initWithWorkspaceDataSource:startupController:systemService:delegate:'},
    'locked':{7:'lockScreenCoordinator',10:'areAllWindowScenesUILocked'},
    'active':{9:'_shim_activeSwitcherController',12:'layoutStatePrimaryElement',15:'workspaceEntity',
              18:'applicationSceneEntity',21:'sceneHandle',24:'application',27:'bundleIdentifier'},
    'scene':{31:'setDelegate:',168:'enumerateScenesWithBlock:'},
    'each':{3:'sceneManager:didAddScene:'},'handle':{15:'existingSceneHandleForSceneIdentity:'}
}


def inspect(lab,report):
    s=read_source(lab,PINS,'Restart')
    code,m=s.code,s.method
    init=report['controller']['controller'][0]
    did=report['composition']['did'][0]
    code('controller',init+271*4)
    code('launch',did+210*4)
    app=s.named(did+56*4,'SBApplicationController')
    record=s.named(init+88*4,'SBApplication')
    restriction=s.named(init+31*4,'SBApplicationRestrictionController')
    for i,kind in enumerate(('system','legacy')):
        setter=report['snapshots']['flags'][0]+i*12
        need(s.pair(init+(271+6*i)*4)==s.pair(setter),'Deferred flag '+kind)
        code(kind,m(app,SELECTORS['controller'][5+6*i]))
    code('apps',m(app,'allApplications'))
    flush=code('flush',m(record,'flushSnapshotsForAllScenes'))
    code('predicate',s.ptr(s.pair(flush+23*4)+16))
    full=code('full',m(record,'flushSnapshotsForAllScenesIncludingAllLegacyImages'))
    need(s.string(s.ptr(s.pair(full+76*4)+16))=='LaunchImages','Legacy path component')
    code('observe',m(restriction,'addObserver:'))
    s.named(init+283*4,'SBFMobileKeyBag')
    s.named(init+310*4,'SBAppProtectionCoordinator')
    s.named(init+316*4,'SBApplicationRestrictionMonitoringServer')
    source=s.named(did+210*4,'SBRestartManagerWorkspaceDataSource')
    mgr=s.named(did+214*4,'SBRestartManager')
    scene=s.named(did+254*4,'SBSceneManager')
    face=s.named(did+294*4,'SBFaceContactExpectationManager')
    s.named(did+305*4,'SBBiomeAppearanceChangeObserver')
    for key,name in [('manager',SELECTORS['launch'][9]),('bind',SELECTORS['manager'][27]),
            ('initialized','isInitialized'),('pending','isPendingExit'),
            ('query','_isPendingExitIncludingExternallyControlledReasons:'),
            ('insert','_addPendingExternallyControlledRestartReason:'),
            ('remove','_removePendingExternallyControlledRestartReason:'),
            ('transition','startupTransition'),('request','pendingRestartTransitionRequest')]:
        code(key,m(mgr,name))
    tr=s.named(s.ranges['manager'][0]+32,'SBStartupTransitionController')
    code('current',m(tr,'startupTransition'))
    code('locked',m(source,'isUILocked'))
    code('active',m(source,'activePrimaryApplicationBundleID'))
    cfg=s.ptr(s.pair(report['sb_entry']['entry']+1284*4)+16)
    sb=s.named(s.ptr(s.pair(cfg+23*4)+16),'SpringBoard')
    getter=code('coordinator',m(sb,'lockScreenCoordinator'))
    need(s.u(s.pair(getter,4))==1528,'Lock coordinator offset')
    sm=code('scene',m(scene,SELECTORS['launch'][49]))
    code('each',s.pair(sm+158*4))
    code('added',m(scene,'sceneManager:didAddScene:'))
    code('handle',m(scene,'existingSceneHandleForScene:'))
    code('lookup',m(scene,'existingSceneHandleForSceneIdentity:'))
    code('face',m(face,SELECTORS['launch'][88]))
    for key,sites in SELECTORS.items():
        for i,sel in sites.items(): s.selector(s.ranges[key][0]+4*i,sel)
    for i,n in [(220,768),(260,1440),(299,2040)]:
        need(s.u(s.pair(did+i*4,4))==n,'Restart offset '+str(i))
    for owner,size in [(source,8),(mgr,73),(tr,64),(scene,136),(face,17)]:
        need(s.u(s.ro(owner)+8)==size,'Restart object size')
    need(set(PINS)==set(s.ranges),'Restart inventory')
    return s.ranges,s.words


def extend(lab,report,arch,parts):
    inventory,b=inspect(lab,report)
    need(inventory==report['restart'],'Changed restart input')
    base=arch=='baseline'
    nop,trap=0xd503201f,0xd4200000
    def add(key,w,calls,refs=None,**groups):
        for name,sites in groups.items():
            for i in sites:
                need(i not in calls,'Repeated call')
                calls[i]=name
        parts['_lab_rs_'+key]=(w,{i:'_lab_'+fn for i,fn in calls.items()},refs or {})
    def frame(key,end,sign=(),begin=0):
        w=list(b[key])
        if base:
            need(w[begin]==0xd503237f and w[end] in (0xd65f0fff,0xd50323ff),'Restart frame '+key)
            w[begin]=nop
            w[end]=nop if w[end]==0xd50323ff else 0xd65f03c0
            for i in sign: w[i]=nop
        return w
    def ref(name,reg=0,load=None): return ('_lab_rs_'+name,reg,load)
    def stop(w,*spans):
        for a,z in spans: w[a:z]=[trap]*(z-a)
    def redirect(w,i,to): w[i]=(w[i]&~0xffffe0)|((to-i)<<5)
    sel=('_lab_kit_init_sel',8,'add1')
    guard=('_lab_guard_cell',8,8)
    guard9=('_lab_guard_cell',9,9)
    stack=('_lab_ev_stack',16,16)

    # Restore the complete normal return path, including the three weak releases.
    w,calls,refs=parts['_lab_st_controller']
    w=w[:271]+list(b['controller'])+[trap]
    for i in (13,23,177,186): redirect(w,i,350)
    if base: w[293]=w[299]=nop; w[349]=0xd65f03c0
    refs.update({271:('_lab_flag_system',8,'rs_flag'),277:('_lab_flag_legacy',8,'rs_flag'),
        283:ref('key_class'),289:stack,297:ref('deferred',16),300:ref('descriptor',8),
        310:ref('protection_class'),316:ref('server_class')})
    for i,fn in {276:'rs_system',282:'rs_legacy',285:'rs_key',286:'identity',303:'ws_arg22',
            308:'rs_wait',309:'st_ignore',312:'rs_new',315:'ev_old8',318:'rs_new',321:'ev_old8',
            324:'rs_observe',326:'st_ignore',327:'st_ignore',328:'st_ignore',329:'st_ignore',
            331:'rs_destroy',333:'rs_destroy',335:'rs_destroy',336:'st_ignore',338:'st_ignore',339:'st_ignore'}.items():
        calls[i]='_lab_'+fn
    parts['_lab_st_controller']=(w,calls,refs)
    w,calls,refs=parts['_lab_ca_did']
    w=w[:210]+list(b['launch'])+w[210:]
    stop(w,(231,246),(271,286))
    for fn,sites in dict(rs_new=[212,216,256,296],rs_manager=[219],ev_old9=[225,265,304],
            st_log=[226,266],identity=[227,267],st_disabled=[229,269],st_ignore=[246,286],
            rs_trace=[253,293],rs_scene=[259],rs_face=[298]).items():
        for i in sites: calls[i]='_lab_'+fn
    refs.update({210:ref('source_class'),214:ref('manager_class'),220:ref('manager_offset',8,'ca_offset25'),
        254:ref('scene_class'),260:ref('scene_offset',8,'rs_signed24'),294:ref('face_class'),
        299:ref('face_offset',8,'offset')})
    parts['_lab_ca_did']=(w,calls,refs)

    for key,end,again in [('system',81,64),('legacy',74,57)]:
        w=frame(key,end)
        w[46]=w[end+1]=trap
        calls={20:'rs_begin',23:'rs_start',24:'st_ignore',29:'rs_apps',30:'identity',35:'hb_enum',
               again:'hb_enum',end-14:'st_ignore',end-12:'rs_end'}
        if key=='system': calls.update({50:'rs_is_system',53:'rs_internal',56:'rs_flush'})
        else: calls[49]='rs_full'
        add(key,w,calls,{8:guard,13:ref('image'),15:ref('migration',1),17:ref('category',2),end-10:guard9})
    add('apps',frame('apps',16),{6:'st_lock',8:'rs_values',9:'identity',12:'st_unlock',20:'identity'})
    add('flush',frame('flush',32),{14:'rs_begin',17:'rs_start',18:'st_ignore',20:'rs_manifest',
        21:'identity',25:'rs_delete',26:'st_ignore',28:'rs_end'},
        {7:ref('image'),9:ref('migration',1),11:ref('category',2),23:ref('builder',2)})
    add('predicate',b['predicate'],{2:'rs_mask'})
    # Exercise the no-preserved-launch-images case. Trap on verbose logging or a nonempty group.
    w=frame('full',519)
    w[520]=trap
    stop(w,(33,55),(89,115),(133,160),(185,394),(400,426),(437,463),(474,496))
    add('full',w,{22:'rs_begin',25:'rs_start',57:'rs_manifest',62:'rs_files',66:'rs_container',
        70:'rs_info',73:'rs_root',78:'rs_append',119:'rs_remove_path',122:'rs_is_system',
        125:'rs_internal',165:'rs_filter',169:'rs_mask',172:'rs_group',178:'rs_matching',
        183:'rs_count',467:'rs_remove_path',505:'rs_end'},
        {10:guard,15:ref('image'),17:ref('migration',1),19:ref('category',2),60:ref('files_class'),
         76:ref('launch_images',2),163:ref('predicate_class'),507:guard9},
        st_log=[27,83,127,394,431,468],st_disabled=[31,87,131,398,435,472],
        identity=[28,58,63,67,71,74,79,84,128,166,173,179,395,432,469],
        st_ignore=[26,55,81,82,115,160,181,426,428,430,463,496,498,500,501,503])
    w=frame('observe',18)
    w[48]=trap
    add('observe',w,{7:'ws_arg2',12:'rs_contains',22:'st_ignore',27:'rs_new',30:'rs_table',
        33:'ev_old8',36:'rs_add_observer',40:'rs_single',41:'identity',45:'rs_initial',46:'st_ignore'},
        {25:ref('hash_class'),37:ref('set_class')})


    add('manager',frame('manager',38),{10:'ws_arg3',12:'ws_arg19',15:'rs_new',19:'rs_service',
        20:'identity',27:'rs_bind'},{8:ref('startup_class',21),17:ref('system_class')},st_ignore=range(29,33))
    w=frame('bind',67)
    for i in (32,33,34,35): redirect(w,i,68)
    w[68]=trap
    add('bind',w,{15:'rs_arg27',17:'rs_arg25',19:'ws_arg23',21:'ws_arg21',29:'rs_super',
        47:'rs_weak',50:'rs_reasons',51:'identity',54:'ev_old8'},
        {23:ref('manager_class',8),26:sel,48:ref('set_class')},st_store=[38,41,44],st_ignore=range(55,59))
    add('locked',frame('locked',16),{7:'rs_coordinator',8:'identity',10:'rs_locked_scenes',12:'st_ignore'},
        {4:('_lab_ev_app',8,None)})
    add('coordinator',b['coordinator'],{},{0:ref('lock_offset',8,'offset')})
    add('active',frame('active',42),{9:'rs_switcher',12:'rs_primary',15:'rs_entity',
        18:'rs_application_scene',21:'rs_scene_handle',24:'rs_application',27:'rs_identifier',46:'identity'},
        {7:ref('switcher_class')},identity=range(10,29,3),st_ignore=range(30,36))
    for key in ('initialized','request','current'): add(key,b[key],{})
    add('transition',frame('transition',9),{5:'st_ignore',13:'rs_current'})
    add('pending',frame('pending',10),{5:'st_ignore',14:'rs_query'})
    add('query',frame('query',20,begin=12),{16:'rs_count'})
    for key,method in [('insert','rs_add_reason'),('remove','rs_drop_reason')]:
        w=frame(key,19)
        w[24]=trap
        add(key,w,{7:'ws_arg2',9:'st_ignore',14:method,23:'st_ignore'})

    w=frame('scene',182,(120,128,154,160))
    w[183]=trap
    add('scene',w,{10:'ws_arg21',19:'rs_super',24:'rs_front',31:'rs_delegate',34:'st_store',
        37:'rs_weak_map',43:'rs_strong_map',98:'rs_types',111:'rs_weak',114:'ws_arg21',
        134:'rs_copy',140:'rs_diagnostics',164:'ws_arg20',168:'rs_enumerate',172:'rs_destroy',174:'rs_destroy'},
        {13:ref('scene_class',8),16:sel,22:ref('front_class'),35:ref('maps',21,'rs_maps'),
         48:ref('caches',21,'rs_caches'),79:ref('counted_class'),85:ref('set_class'),
         87:ref('type_a',8),90:ref('type_b_cell',8,8),93:ref('type_c',9),103:ref('deactivate_class'),
         112:ref('lane',21,21),116:stack,122:('_lab_ev_block_flags',8,'st_double8'),
         126:ref('diagnostic',16),129:ref('descriptor',8),135:ref('name',1),
         145:ref('lane',8,8),150:stack,158:ref('each',16),161:ref('descriptor',8)},
        identity=[25,38,44,99,141],rs_new=[50,55,60,65,70,75,81,105],
        ev_old8=[28,41,47,53,58,63,68,73,78,84,102,108,144],st_ignore=[147,170,175])
    add('each',b['each'],{3:'rs_added'})
    add('added',frame('added',33),{6:'ws_arg3',9:'rs_attach',12:'rs_extensions',15:'rs_handle',
        16:'identity',21:'rs_created',23:'rs_is_legacy',27:'rs_legacy_scene',28:'st_ignore',37:'st_ignore'})
    add('handle',frame('handle',24),{7:'rs_definition',10:'rs_identity',15:'rs_lookup',
        18:'st_ignore',19:'st_ignore',28:'identity'},identity=[8,11,16])
    add('lookup',frame('lookup',27),{6:'ws_arg2',11:'rs_get',17:'rs_get',22:'st_ignore',31:'identity'},
        identity=[12,18])
    w=frame('face',29)
    w[30]=trap
    add('face',w,{8:'ws_arg2',17:'rs_super',22:'rs_weak',23:'st_ignore'},{11:ref('face_class',8),14:sel})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_RESTART').replace('restore_ranges','restart_ranges')


def lines():
    return ['LIBKERNEL SB deferred 2 system sweeps, 4 scene predicates, 1 legacy sweep, 3 launch directories',
            'LIBKERNEL SB controller returned 4, 4 deferred callbacks, 4 restriction observers, 12 weak releases',
            'LIBKERNEL SB restart 4 managers, 4 pending reasons added and removed, 4 idle transitions',
            'LIBKERNEL SB workspace queries 2 locked, 2 unlocked, 2 primary identifiers, 2 empty',
            'LIBKERNEL SB scene managers 4 delegates, 2 strong hits, 1 weak hit, 1 miss, 4 face managers']


def continuation(cache,entry,result):
    block=result['launch_callback']
    block['restart_source']=dict(block.pop('next'),executed=True)
    block['snapshot_migration']=dict(block.pop('controller_next'),executed=True,storage='guest fixtures')
    block.update(stop=305,controller_stop=350,controller_returned=True,
        scene_manager=dict(owner='SBSceneManager',executed=True,backend='local'),
        next=dict(word=305,owner='SBBiomeAppearanceChangeObserver',executed=False),
        first_unlock=dict(registered=True,executed=False))


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    def changed(self,base,n):
        data=read(self,base,n)
        return bytes([data[0]^1])+data[1:] if (base,n)==(address,size) else data
    s=read_source(lab,PINS,'Restart')
    checks=[(a,n,'Restart source '+key) for key,(a,n,_) in report['restart'].items()]
    for key,sites in SELECTORS.items():
        for i,sel in sites.items():
            stub=s.target(report['restart'][key][0]+4*i)
            checks.append((s.pair(stub),160,'Restart selector '+sel))
    for i in (220,260,299):
        checks.append((s.pair(report['composition']['did'][0]+4*i,4),4,'Restart offset '+str(i)))
    checks.append((s.pair(report['restart']['coordinator'][0],4),4,'Lock coordinator offset'))
    for address,size,expected in checks:
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc: need(str(exc)==expected,'Unexpected restart control '+str(exc))
            else: raise AssertionError('Accepted altered input '+expected)
    print('PASS',len(checks),'altered restart, migration and scene inputs rejected')
