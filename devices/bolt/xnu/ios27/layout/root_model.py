"""Read-only source pins for the isolated 24A446 home view layout test."""
from frameworks import need
from entry_model import export,resolve

SB='/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard'
PINS={
    'root_load':(27,'dd1f319537beec79d41939a14d82ab795b9cee06e36c8b0a48a0cb4154291ac2'),
    'root_init':(38,'6fe01f282f33bf401cfb950e6682e7359c49f924009bd24dd3d950324e269d3c'),
    'root_layout':(37,'6f28b9c000fcb9fa349839495e38c48f852f9169014cf15e0754b4d07592de91'),
    'root_child':(5,'3c14c7fef165c60414728fcfd0ef214718e59c233328728fc2f524f0cc47fba1'),
    'root_glass':(30,'dec4d254532ebefe74f9ec770542f789f9509dfe6c7f70ffb7842de010410879'),
    'root_uses':(5,'c05031bdf8283ea319a5b77cab4fd843832a5314a25b689f3112628436c63b4c'),
    'root_icon':(5,'09279461e6259419d2819fd9ba0ff5bb9068291eec3b20e407c01094e80ede85'),
    'root_layer':(6,'2c7d45b76a8b2f5a396044e87f4a78c6ed62c995ecf433aceacdea5d1c64076d'),
    'root_if_loaded':(1,'366773d21418cd847a2452e36b067f534d6ca6fbeb98c77afaa33f532ed44b3a'),
    'root_existing':(5,'4348629310e7b73c37026c68440cff648cb024e2809fcee1f3ad09d6b67784d3'),
    'root_bounds':(19,'41bbacae5d7a5448029d50df12f80d773013b4f070b568a874acd6a0fb68526d'),
}


def inspect(s,ui):
    view=export(s.cache,SB,'_OBJC_CLASS_$_SBHomeScreenView')
    controller=export(s.cache,SB,'_OBJC_CLASS_$_SBHomeScreenViewController')
    uv=export(s.cache,ui,'_OBJC_CLASS_$_UIView')
    vc=export(s.cache,ui,'_OBJC_CLASS_$_UIViewController')
    need(s.ptr(view+8)==uv and s.ptr(controller+8)==vc and s.u(s.ro(view)+8)==440 and
         s.u(s.ro(controller)+8)==1208,'Root inheritance and layout')
    for cls,methods in [(controller,{'load':'loadView'}),
            (view,{'init':'initWithFrame:','child':'statusBarLegibilityView','layout':'layoutSubviews',
                   'glass':'updateGlassGroup','uses':'usesGlassGroup','icon':'iconContentView'}),
            (uv,{'layer':'layer','bounds':'bounds'}),(vc,{'if_loaded':'viewIfLoaded','existing':'_existingView'})]:
        for k,sel in methods.items(): s.code('root_'+k,s.method(cls,sel))
    def pc(key,i=0): return s.ranges['root_'+key][0]+4*i
    for k,i in [('load',6),('init',5),('layout',8)]:
        need(s.named(pc(k,i),'SBHomeScreenView')==view,'Root class reference')
    s.named(pc('init',14),'SBFStatusBarLegibilityView')
    s.named(pc('glass',8),'_UIViewGlassGroup')
    need(s.cache.read(s.ptr(s.pair(pc('load',9),8)),32)==bytes(32),'Initial CGRect')
    for k,i,sel in [('load',13,'initWithFrame:'),('load',17,'setView:'),('init',25,'addSubview:'),
            ('init',32,'updateGlassGroup'),('layout',16,'bounds'),('layout',22,'statusBarLegibilityView'),
            ('layout',29,'setFrame:'),('glass',6,'usesGlassGroup'),('glass',15,'iconContentView'),
            ('glass',19,'_setBackground:'),('bounds',10,'bounds'),('if_loaded',0,'_existingView')]:
        s.selector(pc(k,i),sel)
    for k,i,sel in [('layout',11,'layoutSubviews'),('init',8,'initWithFrame:')]:
        need(s.string(s.pair(pc(k,i)))==sel,'Root super selector')
    for k,i,off in [('init',17,424),('init',26,416),('child',0,424),('uses',0,416),
                    ('icon',0,432),('existing',0,24),('layer',0,176),('bounds',5,176)]:
        need(s.u(s.pair(pc(k,i),1 if off==176 else 4))==off,'Root field '+k)
    for k,i,op in [('load',8,'alloc'),('load',26,'release'),('init',16,'alloc_init'),('glass',10,'alloc_init')]:
        a=pc(k,i)
        need(resolve(s.cache,a,s.u(a))==export(s.cache,'/usr/lib/libobjc.A.dylib','_objc_'+op),'Root ARC '+k)


def extend(add,frame,b):
    view=('_lab_root_class',8,8)
    layer=('_lab_root_layer_offset',8,None)
    add('root_load',frame('root_load',22),{8:'root_alloc',13:'ca_root_init',17:'root_set',26:'root_release'},
        {6:('_lab_root_class',8,0),9:('_lab_root_zero',8,8)})
    add('root_init',frame('root_init',37),{11:'root_super',16:'root_new_child',22:'ev_old8',
        25:'root_add',32:'ca_root_glass'},{5:view,8:('_lab_root_init_sel',8,'add1'),
        14:('_lab_root_child_class',8,0),17:('_lab_root_child_offset',8,'offset'),
        26:('_lab_root_uses_offset',8,'offset')})
    add('root_glass',frame('root_glass',25),{6:'ca_root_uses',10:'root_new_group',15:'ca_root_icon',
        16:'identity',19:'root_background',20:'ws_drop19',29:'root_release'},
        {8:('_lab_root_group_class',8,0)})
    add('root_layout',frame('root_layout',36),{14:'root_super_layout',16:'ca_root_bounds',
        22:'ca_root_child',23:'identity',29:'root_child_frame',30:'ws_drop19'},
        {8:view,11:('_lab_root_layout_sel',8,'add1')})
    for k in ('child','icon','uses','existing'):
        add('root_'+k,b['root_'+k],{4:'identity'} if k=='existing' else {},
            {0:('_lab_root_'+k+'_offset',8,'offset')})
    add('root_if_loaded',b['root_if_loaded'],{0:'ca_root_existing'})
    add('root_layer',b['root_layer'],{},{0:layer})
    add('root_bounds',frame('root_bounds',12,pac=2),{10:'root_read_bounds'},{5:layer})


# These are instruction ranges, not complete initializers. The final word is
# checked against the cache export but never called or replaced with a stub.
START_PINS={
    'start_controller':(37,'beae39a8dc4f1f24629ab899081d517964faec64ba99e723e5dfeb55362e2023'),
    'start_view':(37,'2f4fe0cd5cb615012c9ec4c915dc699c6300cfc2627b6948c94835da26e89a07'),
}


TEARDOWN_PINS={
    'start_controller':(40,'d726eb5269a4700f23ed567e8214070555f260aa3adfb46789937fe90f23e046'),
    'start_view':(41,'89986ec995bd34ca4120c7d162f913ed3083375efcc420c2fe465b9dad0f8bb0'),
}


WEAK_PINS={
    'start_controller':(53,'73e163e7649e1f48014377324b1ab5dae07b1b311c153c99a0284572b5641538'),
    'weak_factory':(15,'45e642849e69098ed8ece03eca3b5a68e4983ce9b856a2210675e6bba4448863'),
}


def inspect_weak(s,pc):
    foundation='/System/Library/Frameworks/Foundation.framework/Foundation'
    table=export(s.cache,foundation,'_OBJC_CLASS_$_NSHashTable')
    need(table==s.named(pc+37*4,'NSHashTable'),'Foundation class identity')
    f=s.code('weak_factory',s.method(s.ptr(table),'weakObjectsHashTable'))
    concrete=s.pair(f+3*4)
    need(s.string(s.ptr(s.ro(concrete)+24))=='NSConcreteHashTable' and s.ptr(concrete+8)==table,
         'Concrete hash table inheritance')
    s.selector(f+8*4,'initWithOptions:capacity:')
    for a,sym in [(f+5*4,'_objc_alloc'),(f+14*4,'_objc_autorelease'),
                  (pc+40*4,'_objc_claimAutoreleasedReturnValue'),(pc+52*4,'_objc_release_x1')]:
        need(resolve(s.cache,a,s.u(a))==export(s.cache,'/usr/lib/libobjc.A.dylib',sym),'Weak table '+sym)
    slot=s.pair(pc+41*4,8)
    need(slot==0x1e4061418 and s.q(slot)==0 and
         s.u(pc+42*4)>>10&4095==s.u(pc+43*4)>>10&4095,'Controller weak table global')


def inspect_traits(s,ui,pc,base):
    home=export(s.cache,SB,'_OBJC_CLASS_$_SBHomeScreenViewController')
    need(s.ptr(home+8)==base and s.method(base,'traitCollection')==0x184877e48 and
         s.method(base,'loadView')==0x1848aba94 and s.method(home,'loadView')==0x225288150,
         'Trait lookup reference addresses')
    need(s.string(s.pair(pc+16*4))=='traitCollection' and s.u(pc+29*4)==0x54000301,
         'Trait selector and image comparison')
    for i in (19,24): s.selector(pc+i*4,'instanceMethodForSelector:')
    for i,symbol in [(13,'_objc_opt_self'),(14,'_objc_claimAutoreleasedReturnValue'),
                     (20,'_dyld_image_header_containing_address'),(25,'_dyld_image_header_containing_address'),
                     (27,'_objc_release_x20')]:
        target='/usr/lib/system/libdyld.dylib' if i in (20,25) else '/usr/lib/libobjc.A.dylib'
        a=pc+i*4
        need(resolve(s.cache,a,s.u(a))==export(s.cache,target,symbol),'Trait lookup '+symbol)


def inspect_start(s,ui,teardown=False,weak_table=False,trait_lookup=False):
    objc='/usr/lib/libobjc.A.dylib'
    parent=export(s.cache,ui,'_OBJC_CLASS_$_UIResponder')
    for key,name in [('start_controller','UIViewController'),('start_view','UIView')]:
        cls=export(s.cache,ui,'_OBJC_CLASS_$_'+name)
        pc=s.code(key,s.method(s.ptr(cls),'initialize'))
        need(s.ptr(cls+8)==parent and s.named(pc+7*4,name)==cls,'Initializer hierarchy '+name)
        for i,symbol in [(9,'_objc_opt_class'),(36,'__class_setCustomDeallocInitiation')]:
            a=pc+4*i
            need(s.u(a)>>26==0x25 and resolve(s.cache,a,s.u(a))==export(s.cache,objc,symbol),
                 'Initializer call '+symbol)
        need(s.u(pc+11*4)==0x54000300 and s.u(pc+35*4)==0xaa1303e0,'Initializer base-class path')
        if not teardown: continue
        ref=pc+37*4
        if name=='UIViewController':
            need(s.pair(ref,8)==0x1e00f3848 and s.named(ref,'NSHashTable')==0x1e6ef91b0,
                 'Hash table receiver')
            s.selector(pc+39*4,'weakObjectsHashTable')
            if weak_table: inspect_weak(s,pc)
            if trait_lookup: inspect_traits(s,ui,pc,cls)
        else:
            cg='/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics'
            slot=export(s.cache,cg,'_kCGColorSpaceExtendedSRGB')
            need(s.pair(ref,8)==0x1e00e71f0 and s.ptr(s.pair(ref,8))==slot==0x1e05a2578 and
                 s.ptr(slot)==0x1e8feacb8 and s.string(s.ptr(s.ptr(slot)+16))=='kCGColorSpaceExtendedSRGB',
                 'Color space constant')
            call=pc+40*4
            need(resolve(s.cache,call,s.u(call))==export(s.cache,cg,'_CGColorSpaceCreateWithName'),
                 'Color space constructor')


def inspect_colour(lab,report):
    """Verify the actual constant, create call, store and continuation. Read only."""
    from startup_source import read_source
    from composition_model import UI
    cg='/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics'
    pins={'colour':(15,'a19c8c5c612a7cd74c4b0ec701a9059ff000f881d6c23f6d7d5206158cde6e85')}
    s=read_source(lab,pins,'UIView colour')
    cls=export(s.cache,UI,'_OBJC_CLASS_$_UIView')
    start=s.method(s.ptr(cls),'initialize')
    need(start==report['composition']['start_view'][0],'UIView class entry')
    a=s.code('colour',start+37*4)
    name=s.ptr(s.pair(a,8))
    need(name==export(s.cache,cg,'_kCGColorSpaceExtendedSRGB') and
         s.string(s.ptr(s.ptr(name)+16))=='kCGColorSpaceExtendedSRGB','Extended RGB constant')
    need(resolve(s.cache,a+12,s.u(a+12))==export(s.cache,cg,'_CGColorSpaceCreateWithName')
         and s.pair(a+16,8)==0x1e4062740 and s.target(a+56)==0x18492df98,'UIView colour handoff')
    return dict(ranges=s.ranges,operand=s.ptr(name),store=s.pair(a+16,8),tail=s.target(a+56))


def extend_start(add,frame,trap,teardown=False,weak_table=False):
    if weak_table:
        add('weak_factory',frame('weak_factory',10),{5:'weak_alloc',8:'weak_init',14:'weak_autorelease'},
            {3:('_lab_weak_class',0,None)})
    for key in START_PINS:
        if weak_table and key=='start_controller':
            # The same base-class branch as the preceding probe, now through
            # the store and tail release. No subclass initialization here.
            w=frame(key,34,48)
            add(key,w[:12]+[trap]*23+w[35:],
                {9:'init_class',36:'register_dealloc',39:'hash_factory',40:'hash_claim',52:'hash_drop'},
                {7:('_lab_start_controller_class',20,0),37:('_lab_hash_receiver',8,0),
                 41:('_lab_hash_slot',8,'replace')})
            continue
        w=frame(key,34)
        if teardown:
            # Return the next original call's argument without calling the service.
            controller=key=='start_controller'
            argument=('_lab_hash_receiver',8,0) if controller else ('_lab_colour_slot',8,8)
            add(key,w[:12]+[trap]*23+w[35:-1]+w[30:35],{9:'init_class',36:'register_dealloc'},
                {7:('_lab_'+key+'_class',20,0),37:argument})
            continue
        # The original class equality branch at 11 must take us to 35.
        # Return the argument to the unavailable call via the method's own
        # register restore sequence. No class-ready state is recorded.
        add(key,w[:12]+[trap]*23+[w[35]]+w[30:35],{9:'init_class'},
            {7:('_lab_'+key+'_class',20,0)})


def subclass(part,frame,trap):
    # Reuse the base entry and its actual receiver comparison. An unexpected
    # cross-image override reaches the end of the measured range and fails.
    words,calls,refs=part
    words[12:35]=frame('start_controller',34,48)[12:35]
    words.append(trap)
    refs.update({7:('_lab_start_controller_class',20,'trait_base'),
                 16:('_lab_trait_selector',8,'init21')})
    # Class objects are immortal. Use the guest's ordinary retain fallback
    # for the claim and its register-specific release helper.
    calls.update({13:'_objc_opt_self',14:'_objc_retain',19:'_lab_trait_method',20:'_lab_trait_image',
                  24:'_lab_trait_method',25:'_lab_trait_image',27:'_objc_release_x20'})


def verify_stop(text,teardown=False,weak_table=False,trait_lookup=False,auto_init=False,lifetime=False,construct=False,scene_assistant=False,delegate_context=False,extended_srgb=False,colour_store=False,animation_registry=False):
    expected=['ROOTINIT UIResponder allocated and weak cleared',
              'ROOTINIT UIViewController +initialize stopped before _class_setCustomDeallocInitiation',
              'ROOTINIT UIView +initialize stopped before _class_setCustomDeallocInitiation',
              'ROOTINIT blocked before SpringBoard allocation, no owned view']
    if teardown:
        expected=expected[:1]+[
            'ROOTINIT local 4 disposals, 2 initiations, 1 deferred, weak cleared',
            'ROOTINIT UIViewController registered, before +[NSHashTable weakObjectsHashTable]',
            'ROOTINIT UIView registered, before CGColorSpaceCreateWithName extended sRGB',
            expected[-1]]
    if weak_table:
        expected[2:3]=[
            'ROOTINIT weak table duplicate and equal 1, collision 2, released 0',
            'ROOTINIT UIViewController base returned, table retained after pool, member 1 then 0']
    if trait_lookup:
        expected[3:3]=[
            'ROOTINIT lookup inherited traitCollection, distinct loadView, missing rejected',
            'ROOTINIT SBHomeScreenViewController inherited +initialize returned, 2 UIKitCore lookups']
    if auto_init:
        expected.insert(3,'ROOTINIT local +initialize parent then child once, 3 allocations released')
        expected.insert(6,'ROOTINIT objc_alloc initialized UIViewController then SBHomeScreenViewController once')
        expected[-1]='ROOTINIT allocation refused, unbound UIViewController -init and _objc_initiateDealloc, no owned view'
    if lifetime:
        expected.insert(4,'ROOTINIT local initiation inline 1, queued 1, weak zero before both, live rejected')
        expected.insert(8,'ROOTINIT inherited initiation bound, SpringBoard dealloc override metadata only')
        expected[-1]='ROOTINIT allocation refused before SBHomeScreenViewController dealloc, UIKit init unbound, no owned view'
    if construct:
        expected[9:9]=[
            'ROOTINIT scene weak offset 1104, wrong field rejected, zeroed nil, claim 1 then released',
            'ROOTINIT nonnil SBWindowScene assistantController metadata only']
        expected[-1]='ROOTINIT dealloc preflight refused before storage, init calls 0, releases 0, no owned view'
    if scene_assistant:
        expected[10:11]=[
            'ROOTINIT context strong assistant identity, replace, clear, drop and weak zero',
            'ROOTINIT scene needs SBAbstractWindowSceneDelegate, absent and wrong type rejected, init unbound']
    if delegate_context:
        expected.insert(12,'ROOTINIT SBApp 2360 empty then stable partial record, invalid inputs rejected, delegate init not entered')
    if extended_srgb:
        expected[-2:-1]=[
            'ROOTINIT UIView registered, extended sRGB name from UIKit prefix',
            'ROOTINIT guest extended sRGB 6 conversions, signed round trips, knees, failures rejected',
            'ROOTINIT guest colour owner released once, UIView initialization incomplete']
    if colour_store:
        expected[-3:-3]=[
            'ROOTINIT interpreted UIView store, missing name and duplicate store rejected',
            'ROOTINIT separate drawLayer reader, wrong slot rejected, fill and stroke share identity']
    if animation_registry:
        expected[-3:-3]=[
            'ROOTINIT AnimationKit metadata, UIKit definition and 3 protocol requirements matched',
            'ROOTINIT guest first definition stable, invalid bindings rejected, Swift table unresolved']
    rows=text.splitlines()
    need([r for r in rows if r.startswith('ROOTINIT ')]==expected and
         rows.index('WINDOW visibility resumed')<rows.index(expected[0]),'UIKit initialization boundary')


def inspect_colour_store(lab,report):
    """Identify the producer, the actual next call, and the separate drawing reader."""
    from startup_source import read_source
    from composition_model import UI
    cg='/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics'
    animation='/System/Library/PrivateFrameworks/AnimationKit.framework/AnimationKit'
    pins={
        'caller':(6,'3141c4deb63b13c916a4ad713d527d6ecf2a260b7b53e9b48698ee558ae2a368'),
        'tail':(16,'ecb50bc0f094d4a53ccb9529d52f57b9ca5447d61c8b0e2c9e1349600f72ef58'),
        'draw_entry':(12,'540524f4202fb86f630ec33dd60ca28eb198c1654a0ebf2d7535a254a4369861'),
        'reader':(8,'89fc1627012a1222f58301c5ca8571a1dc627de297fdeea24cfe85874ed755d4'),
    }
    s=read_source(lab,pins,'UIView colour storage')
    view=export(s.cache,UI,'_OBJC_CLASS_$_UIView')
    init=s.method(s.ptr(view),'initialize')
    caller=s.code('caller',init+37*4)
    tail=s.code('tail',s.target(init+51*4))
    draw=s.code('draw_entry',s.method(view,'drawLayer:inContext:'))
    reader=s.code('reader',draw+53*4)
    info=report['extended_srgb']
    need(s.pair(caller+16,8)==info['store']==s.pair(reader,8)==0x1e4062740,
         'UIView matching colour slot')
    need(tail==info['tail'] and s.u(tail+16)==0xd2800000,'Animation metadata request')
    need(s.u(draw+44)==0xaa0303f5,'Drawing context argument')
    for pc,lib,symbol in [
        (caller+12,cg,'_CGColorSpaceCreateWithName'),
        (reader+16,cg,'_CGContextSetFillColorSpace'),
        (reader+28,cg,'_CGContextSetStrokeColorSpace'),
        (tail+20,animation,'_$s12AnimationKit08PlatformA12HostRegistryCMa'),
        (tail+48,animation,'_$s12AnimationKit08PlatformA12HostRegistryC13setDefinitionyyAA0cadG0_pXpFZ')]:
        need(resolve(s.cache,pc,s.u(pc))==export(s.cache,lib,symbol),'Colour import '+symbol)
    return dict(ranges=s.ranges,slot=info['store'],tail='PlatformAnimationHostRegistry.setDefinition')
