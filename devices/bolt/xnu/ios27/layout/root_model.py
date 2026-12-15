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
