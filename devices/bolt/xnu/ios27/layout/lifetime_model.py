"""Inspect 24A446 lifetime and initializer call sites without invoking them."""
from startup_source import read_source
from root_model import SB
from composition_model import UI
from entry_model import export,resolve
from frameworks import need

PINS={
    'init':(3,'1effa30749c5a6819cdd9f6b0fa18d381e6f32144c26afe6d45fdef1d28d8222'),
    'nib_prefix':(28,'7708c5d4cfec8543b2c52a227e58c6a1abf57f7ca277e0aede54904b7f7c3664'),
    'scene_prefix':(35,'35e1a77461b625905e64f7c1785141050801f9622bcac927a708168246a8a668'),
    'initiate':(37,'b17f6b28053bf2e789229351587e2a8d48edbb32f53d3a84fb5929cfa7494379'),
    'finish':(3,'7f8824d1cf479f118309e2e03dc36621bc67d4cc4bd9303240e7bade7c250f4b'),
    'child_dealloc_prefix':(10,'691e34252cac1fb160baf1d179592f4e39b52b75a8b643952fd6ef76f35ec968'),
}

def inspect(lab):
    s=read_source(lab,PINS,'Controller lifetime')
    base=export(s.cache,UI,'_OBJC_CLASS_$_UIViewController')
    child=export(s.cache,SB,'_OBJC_CLASS_$_SBHomeScreenViewController')
    need(s.ptr(child+8)==base,'Controller parent')
    nib='initWithNibName:bundle:'
    scene='initWithWindowScene:contextProvider:iconManager:appearanceController:'
    a=s.code('init',s.method(base,'init'))
    s.selector(a+8,nib)
    b=s.code('nib_prefix',s.method(base,nib))
    c=s.code('scene_prefix',s.method(child,scene))
    need(s.named(c+23*4,'SBHomeScreenViewController')==child and s.string(s.pair(c+26*4))==nib and
         s.named(b+13*4,'UIViewController')==base and s.string(s.pair(b+16*4))=='init' and
         resolve(s.cache,c+31*4,s.u(c+31*4))==resolve(s.cache,b+19*4,s.u(b+19*4))==0x188000ac0,'Superclass initializer calls')
    a=s.code('initiate',s.method(base,'_objc_initiateDealloc'))
    need(s.u(s.pair(a+4,4))==376 and s.target(a+7*4)==a+8*4,'Controller flags and handoff')
    t=a+13*4
    need(resolve(s.cache,t,s.u(t))==export(s.cache,'/usr/lib/system/libsystem_pthread.dylib',
                                             '_pthread_main_np'),'Main thread predicate')
    s.selector(a+22*4,'dealloc')
    lib='/usr/lib/system/libdispatch.dylib'
    need(s.ptr(s.pair(a+23*4,8))==export(s.cache,lib,'__dispatch_main_q') and
         s.ptr(s.pair(s.target(a+36*4)))==export(s.cache,lib,'_dispatch_async_f'),'Deferred dealloc queue')
    f=s.code('finish',s.ptr(s.pair(a+25*4,8)))
    need(s.string(s.ptr(s.pair(f,8)))=='dealloc','Deferred dealloc selector')
    d=s.code('child_dealloc_prefix',s.method(child,'dealloc'))
    need(d!=s.method(base,'dealloc'),'Distinct SpringBoard teardown')
    return s.ranges


def inspect_construction(lab):
    # Read-only evidence. The first call is a direct helper, not -windowScene.
    pins={
        'destructor':(66,'d0da65e21a18a4ad861d69876b0bd1541fb73b9404b4f3a97e929f3dd228a89f'),
        'scene_read':(14,'9924c34e6cf65498863dff67f8aa57dce6f4281f9f2c2e5e501bad2faf04d103'),
    }
    s=read_source(lab,pins,'Controller construction')
    child=export(s.cache,SB,'_OBJC_CLASS_$_SBHomeScreenViewController')
    scene=export(s.cache,SB,'_OBJC_CLASS_$_SBWindowScene')
    d=s.code('destructor',s.method(child,'dealloc'))
    w=s.code('scene_read',s.target(d+8*4))
    ro=s.ro(child)
    # First weak-layout run skips six pointer slots and describes one weak word.
    layout=s.cache.read(s.ptr(ro+56),3)
    offset=s.u(s.pair(w+4*4,4))
    need(layout==bytes.fromhex('615400') and s.u(ro+4)==1008 and s.u(ro+8)==1208 and
         s.u(ro+4)+(6+1+5)*8==offset==1104,'Scene weak layout')
    for call,symbol in [(w+7*4,'_objc_loadWeakRetained'),(w+13*4,'_objc_autoreleaseReturnValue'),
                        (d+9*4,'_objc_claimAutoreleasedReturnValue')]:
        need(resolve(s.cache,call,s.u(call))==export(s.cache,'/usr/lib/libobjc.A.dylib',symbol),
             'Window scene ownership '+symbol)
    s.selector(d+11*4,'assistantController')
    need(s.method(scene,'assistantController')==0x224af9254,'Scene next method')
    return dict(ranges=s.ranges,offset=offset,weakLayout=layout.hex())


def inspect_scene_assistant(lab):
    """Resolve the forwarding chain without executing or modifying cache code."""
    pins={
        'scene':(19,'53a271fe9b9a397b21f777b6642351afe5b7a57db77f79f236c70dff8e28b568'),
        'checked_delegate':(42,'6e8d575001b4269cad3f3d974984079b0e28d7f26450932beb97bb879504d7d9'),
        'failure':(22,'db41911287007d1b2c96fe4efa8bb026f9a5006f16a8767414fa02f80e9dbc38'),
        'delegate':(5,'35795e02625f9924b9a8c973f3ded84ba5f6deee5dfac0bcbcb7f1bfcf7694ba'),
        'forward':(19,'9afc0bb25900418077b6dc03bafe45a231f930de0337effff117d30eb6d9ad17'),
        'context':(2,'97e30794dfd151d1289edf24335520cab1e7e438f9a9a4820f48dcf4cf526003'),
        'box':(2,'dfb556a413c8bda5332942d0202e8d5f1e52f45158aec3676294cf11ad5909cb'),
        'get':(2,'bd237e5d99f6462770946dd64c9d5273577f92aeb78154ba485fef49e0d73851'),
        'set':(3,'20955c8af31711c1ad292191da82bafd9a144c6576729a128b0b79b2ffcd0fcc'),
        'delegate_init_prefix':(22,'29eb9e7ec20f0fc7fd449540952d1e41462bc1a04c2f44f209a41f1b88bf4f96'),
    }
    s=read_source(lab,pins,'Scene assistant')
    def method(key,owner,name):
        cls=export(s.cache,UI if owner=='UIScene' else SB,'_OBJC_CLASS_$_'+owner)
        return s.code(key,s.method(cls,name))
    def objc(name): return export(s.cache,'/usr/lib/libobjc.A.dylib','_objc_'+name)
    for key,owner,first in [('scene','SBWindowScene','_abstractWindowSceneDelegate'),
                            ('forward','SBAbstractWindowSceneDelegate','_sbWindowSceneContext')]:
        a=method(key,owner,'assistantController')
        s.selector(a+16,first)
        s.selector(a+28,'assistantController')
        for i,fn in [(5,'claimAutoreleasedReturnValue'),(8,'claimAutoreleasedReturnValue'),
                     (10,'release_x19'),(18,'autoreleaseReturnValue')]:
            pc=a+i*4
            need(resolve(s.cache,pc,s.u(pc))==objc(fn),'Assistant ownership '+fn)
    a=method('checked_delegate','SBWindowScene','_abstractWindowSceneDelegate')
    s.selector(a+28,'delegate')
    s.named(a+40,'SBAbstractWindowSceneDelegate')
    for i,fn in [(12,'opt_class'),(19,'opt_isKindOfClass')]:
        pc=a+i*4
        need(resolve(s.cache,pc,s.u(pc))==objc(fn),'Delegate type check '+fn)
    f=s.code('failure',s.target(a+160))
    s.named(f+28,'NSAssertionHandler')
    s.selector(f+36,'currentHandler')
    s.selector(f+76,'handleFailureInMethod:object:file:lineNumber:description:')
    d=method('delegate','UIScene','delegate')
    need(s.u(s.pair(d,4))==24 and resolve(s.cache,d+16,s.u(d+16))==objc('retainAutoreleaseReturnValue'),
         'Delegate slot')
    i=method('delegate_init_prefix','SBAbstractWindowSceneDelegate','init')
    s.selector(i+76,'applicationController')
    c=method('context','SBAbstractWindowSceneDelegate','_sbWindowSceneContext')
    s.selector(c+4,'object')
    b=method('box','SBMainThreadDeallocBox','object')
    g=method('get','SBWindowSceneContext','assistantController')
    w=method('set','SBWindowSceneContext','setAssistantController:')
    need([((s.u(pc)>>10)&4095)*8 for pc in (c,b,g)]==[40,16,24] and
         (s.u(w+4)>>10)&4095==24 and s.ptr(s.pair(s.target(w+8)))==objc('storeStrong'),
         'Assistant slot and strong setter')
    cls=export(s.cache,SB,'_OBJC_CLASS_$_SBAssistantSceneController')
    prot=s.ptr(s.ro(cls)+40)
    need(s.q(prot)==4 and 'SBAssistantSceneControlling' in
         [s.string(s.ptr(s.ptr(prot+8*i+8)+8)) for i in range(4)],'Assistant value class')
    return dict(ranges=s.ranges,offset=24,ownership='strong',delegate='SBAbstractWindowSceneDelegate')


def inspect_delegate_context(lab,report):
    """Identify the required SBApp provider, including the nil diagnostic."""
    pins={
        'init_and_nil':(71,'4faf793732b9f425a18001c520113fc95348165fad255b5ed3d66df35564ac39'),
        'getter':(5,'8d6255bafa7b6b6c3a6424d442b23cfdb2d52c48ce095a171d29122ab2ab161c'),
        'creation':(15,'e4e1db2a9f8f4d570664ebd3d5ae7f436828fd95fee816196c7ae6a38d12e10d'),
    }
    s=read_source(lab,pins,'Delegate context')
    delegate=export(s.cache,SB,'_OBJC_CLASS_$_SBAbstractWindowSceneDelegate')
    principal=export(s.cache,SB,'_OBJC_CLASS_$_SpringBoard')
    a=s.code('init_and_nil',s.method(delegate,'init'))
    need(s.named(a+7*4,'SBAbstractWindowSceneDelegate')==delegate and
         s.string(s.pair(a+10*4))=='init' and
         resolve(s.cache,a+13*4,s.u(a+13*4))==0x188000ac0,'Delegate superclass send')
    need(s.pair(a+16*4)==export(s.cache,SB,'_SBApp'),'Principal global')
    s.selector(a+19*4,'applicationController')
    need(s.u(a+21*4)==0xb40004c0 and s.string(s.ptr(s.pair(a+65*4)+16))=='[SBApp applicationController]'
         and s.string(s.ptr(s.pair(a+68*4)+16))=='%@ was nil on %s:%d','Required controller diagnostic')
    for i,fn in [(20,'_objc_claimAutoreleasedReturnValue'),(24,'_objc_release_x8')]:
        pc=a+i*4
        need(resolve(s.cache,pc,s.u(pc))==export(s.cache,'/usr/lib/libobjc.A.dylib',fn),
             'Delegate ownership '+fn)
    need(s.u(a+22*4)==0xf9401e68 and s.u(a+23*4)==0xf9001e60 and
         s.cache.read(s.ptr(s.ro(delegate)+16),3)==bytes.fromhex('021400'),'Delegate strong field 56')
    s.selector(a+26*4,'_pipelineManager')
    g=s.code('getter',s.method(principal,'applicationController'))
    start=report['composition']['did'][0]+56*4
    b=s.code('creation',start)
    provider=s.named(b,'SBApplicationController')
    init='initWithTelephonyStateProvider:'
    s.selector(b+7*4,init)
    need(s.method(provider,init)==report['controller']['controller'][0] and
         s.pair(g,4)==s.pair(b+8*4,4) and s.u(s.pair(g,4))==2360,'Principal producer and getter')
    return dict(ranges=s.ranges,principal='SBApp',slot=2360,delegateSlot=56,
                provider='SBApplicationController',initializer=init)
