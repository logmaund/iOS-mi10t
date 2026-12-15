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
