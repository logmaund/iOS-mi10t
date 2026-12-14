"""24A446 Darwin notification registration, main queue callback and language lookup."""
import hashlib,json,struct
from inventory import audit
from frameworks import need
from entry_model import branch,page,resolve,export,OBJC
from method_index import method_lists,method_entries
from sqlite_model import CF

SWIFT='/usr/lib/swift/libswiftCore.dylib'
DISPATCH='/usr/lib/system/libdispatch.dylib'
NAME='com.apple.language.changed'
PINS={
    'main':(152,'bb8d9a2cdeb7004ba6be91bd268d7c78d697cfdd3b268fc5811f4581322000d8'),
    'center':(27,'712827cc9ca78e561e3e5dbc6d4cd7986b06a5865d0be857ae001bbec1bc8aac'),
    'ready':(5,'e141cebe63ff22ae646d1b02d1a8199975bf4473a4a95c00f43484947e330043'),
    'slow':(5,'c229569256e370615c4d6b9d3241ddc5e9f4af48a1ac23baab681313d67a77f2'),
    'make':(13,'b0eaba3348b424971dbe48f7b0e9aa9c30c7dfe0216b6894402b9b2f102afdd2'),
    'add':(77,'d33252c3cb57d7302dfc482d85573943d33606927c8458f148ee842d181ba59e'),
    'callback':(5,'3b99ce03602403538c6d11dac54f5e406595dd49e639664023a5096d8e71ab0a'),
    'invoke':(266,'00f9c5e93603879e4f2b1ded6cd1d9986780fb70655db83e4e78811caf58ad4a'),
    'getter':(3,'fd76a25ae5b77f026dfd0ed424e6c10b6cc7ae249c5f368b79db920d2ac8cf35'),
    'private':(30,'661c7663344e8552d9d078d3ddc48c8edcffac91c1a2b2d3be3a5670100e50ac'),
    'initialize':(6,'9fbd126a9694d16d9aff31f2f5d78a62840ad7aff63f19da4cb2cca973061e4c'),
}


def inspect(lab,report):
    folder=lab/'storage-lab/userspace'
    c=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    low=c.maps[0][0]
    def u(a): return audit.u32(c.read(a,4),0)
    def q(a): return struct.unpack('<Q',c.read(a,8))[0]
    def ptr(a): return low+(q(a)&0x3ffffffff)
    def string(a): return audit.string(c.read(a,192),0)
    def pair(a,scale=1): return page(a,u(a))+(u(a+4)>>10&4095)*scale
    def target(a): return branch(a,u(a))
    def call(a,image,sym):
        addr=export(c,image,sym)
        need(resolve(c,a,u(a))==addr,'Language call '+sym)
        return addr
    def selector(pc,name):
        stub=target(pc)
        need(u(stub)&0x9f00001f==0x90000001 and u(stub+4)&0xffc003ff==0x91000021 and
             u(stub+8)>>26==5 and string(pair(stub))==name,'Language selector '+name)
    def dispatch(pc,symbol):
        stub=target(pc)
        need(ptr(pair(stub))==export(c,DISPATCH,symbol) and
             (u(stub+8),u(stub+12))==(0xf9400230,0xd71f0a11),'Language dispatch '+symbol)
    def block(a):
        need(u(a+8)==0x50000000 and not u(a+12) and q(ptr(a+24)+8)==32,'Language global block')
        return ptr(a+16)
    ranges,b={},{}
    def code(key,addr):
        count,digest=PINS[key]
        raw=c.read(addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,'Language source '+key)
        ranges[key]=[addr,len(raw),audit.mix(audit.SEED,raw)]
        b[key]=struct.unpack('<%dI'%count,raw)
        return addr
    main=code('main',report['sb_entry']['entry'])
    center=code('center',call(main+133*4,CF,'_CFNotificationCenterGetDarwinNotifyCenter'))
    ready=code('ready',target(center+84))
    slow=code('slow',target(center+100))
    dispatch(slow+16,'_dispatch_once')
    make=code('make',block(pair(slow+8)))
    call(make+32,CF,'__CFXNotificationCenterCreate')
    need(pair(ready)==pair(center+16) and pair(center+48,8)==pair(slow) and
         pair(center+64,8)==pair(make+36,8) and q(pair(make+24))==0x100000002,'Darwin center state')
    add=code('add',call(main+143*4,CF,'_CFNotificationCenterAddObserver'))
    call(add+57*4,CF,'__CFXNotificationRegisterObserver')
    name=pair(main+134*4)
    need(q(name+24)==len(NAME) and string(ptr(name+16))==NAME,'Language notification')
    cb=code('callback',pair(main+136*4))
    need(ptr(pair(cb,8))==export(c,DISPATCH,'__dispatch_main_q'),'Main queue')
    dispatch(cb+16,'_dispatch_async')
    invoke=code('invoke',block(pair(cb+8)))
    locale=ptr(pair(main+144*4,8))
    need(locale==export(c,CF,'_OBJC_CLASS_$_NSLocale')==ptr(pair(invoke+56*4,8)) and
         pair(main+148*4,8)==pair(invoke+62*4,8) and not q(pair(main+148*4,8)),'Language slot')
    selector(main+146*4,'preferredLanguages')
    for i,s in [(16,'setupManager'),(19,'isInSetupMode'),(24,'lockScreenCoordinator'),
                (27,'hasUIEverBeenLocked'),(58,'preferredLanguages'),(65,'isEqualToArray:')]:
        selector(invoke+i*4,s)
    for pc in (main+147*4,invoke+17*4,invoke+25*4,invoke+59*4):
        call(pc,OBJC,'_objc_claimAutoreleasedReturnValue')
    call(main+151*4,OBJC,'_objc_release_x9')
    call(invoke+21*4,OBJC,'_objc_release_x19')
    call(invoke+52*4,OBJC,'_objc_release_x0')
    need(pair(invoke+36,8)==pair(invoke+249*4,8)==pair(main+48,8),'Callback guard')
    with c.base.open('rb') as f:
        f.seek(464)
        strings=low+q(low+struct.unpack('<Q',f.read(8))[0]+48)
    methods={}
    meta=ptr(ptr(locale)+32)&~7
    for _,table in method_lists(c,ptr(meta+32),len(c.images)):
        for i,(sel,typ,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(c,table))):
            key=string(strings+sel)
            if key in ('preferredLanguages','_preferredLanguages'):
                need(key not in methods and string(strings+typ)=='@16@0:8','NSLocale method '+key)
                methods[key]=table+16+12*i+delta
    getter=code('getter',methods['preferredLanguages'])
    need(ptr(pair(getter,8))==locale,'NSLocale receiver')
    selector(getter+8,'_preferredLanguages')
    private=code('private',methods['_preferredLanguages'])
    call(private+56,SWIFT,'_$ss22_ContiguousArrayBufferV08_asCocoaB0yXlyF')
    call(private+84,OBJC,'_objc_autoreleaseReturnValue')
    call(private+112,SWIFT,'_swift_once')
    need(pair(private+16,8)==pair(private+88),'Locale once slot')
    code('initialize',pair(private+96))
    return ranges,b


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['language'],'Language inputs changed')
    def frame(key,ret,sign=None):
        w=list(b[key])
        if arch=='baseline':
            need(w[0]==0xd503237f and w[ret] in (0xd50323ff,0xd65f0fff),'Language frame')
            w[0]=0xd503201f
            w[ret]=0xd65f03c0 if w[ret]==0xd65f0fff else 0xd503201f
            if sign is not None:
                need(w[sign]==0xdac123f0,'Callback signature')
                w[sign]=0xd503201f
        return w
    main,calls,refs=parts['_lab_sb_prefix']
    need(b['main'][:133]==main,'Language entry boundary')
    w=list(b['main'])
    if arch=='baseline': w[138]=0xd503201f
    calls.update({133:'_CFNotificationCenterGetDarwinNotifyCenter',143:'_CFNotificationCenterAddObserver',
                  146:'_lab_send_languages',147:'_lab_lang_claim',151:'_lab_release_x9'})
    refs.update({134:('_lab_lang_name',3,None),136:('_lab_lang_callback',16,None),
                 144:('_lab_locale_class',8,0),148:('_lab_languages',8,'replace9')})
    parts['_lab_sb_prefix']=(w,calls,refs)
    center=frame('center',20)
    trap=0xd4200000
    center[9]=trap  # No CF process-fork handling in this client.
    parts['_CFNotificationCenterGetDarwinNotifyCenter']=(center,
        {21:'_lab_center_ready',25:'_lab_center_slow'},
        {4:('_lab_center_flags',19,'center_flags'),12:('_lab_center_token',8,8),16:('_lab_center',8,0)})
    parts['_lab_center_ready']=(b['ready'],{},{0:('_lab_center_flags',8,None)})
    parts['_lab_center_slow']=(b['slow'],{4:'_lab_center_once'},
        {0:('_lab_center_token',0,None),2:('_lab_make_block',1,None)})
    parts['_lab_center_make']=(frame('make',12),{8:'_lab_center_create'},
        {3:('_lab_allocator',8,None),6:('_lab_center_config',1,None),9:('_lab_center',8,'store_arg64')})
    add=frame('add',53)
    add[72]=add[76]=trap  # unsupported observer flags and invalid CF type
    parts['_CFNotificationCenterAddObserver']=(add,
        {13:'_lab_center_check',15:'_lab_center_type',57:'_lab_register_notification'},
        {29:('_lab_any_name',9,None),36:('_lab_any_object',9,None),40:('_lab_null_observer',8,8)})
    parts['_lab_lang_callback']=(b['callback'],{4:'_lab_lang_enqueue'},
        {0:('_lab_lang_main',0,0),2:('_lab_change_block',1,None)})
    parts['_lab_locale_getter']=(b['getter'],{2:'_lab_send_private_languages'},{0:('_lab_locale_class',8,0)})
    parts['_lab_locale_private']=(frame('private',17,26),
        {11:'_lab_language_source',14:'_lab_bridge_list',21:'_objc_autorelease',28:'_lab_locale_once'},
        {4:('_lab_locale_token',8,8),8:('_lab_locale_storage',20,None),12:('_lab_language_type',1,1),
         22:('_lab_locale_token',0,None),24:('_lab_locale_init',16,None)})
    parts['_lab_locale_init']=([*b['initialize'],0xd65f03c0],{},{0:('_lab_locale_state',8,None)})
    # Preserve the original TBZ at 66 and the busy check at 55. Stop each
    # decision before logging or applying a change, then check the saved guard.
    code=frame('invoke',261)
    w=[trap]*len(code)
    for start,end in ((0,30),(51,67),(87,89),(248,262)): w[start:end]=code[start:end]
    for i in (67,89):
        w[i]=0x94000000
        w[i+1]=0x14000000|(248-i-1)
    parts['_lab_language_invoke']=(w,
        {16:'_lab_setup_manager',17:'_objc_retain',19:'_lab_setup_mode',21:'_objc_release_x19',
         24:'_lab_no_manager',25:'_lab_nil',27:'_lab_nil',52:'_objc_release',
         58:'_lab_send_languages',59:'_lab_lang_claim',65:'_lab_compare_languages',
         67:'_lab_languages_same',89:'_lab_languages_changed'},
        {9:('_lab_guard_cell',8,8),13:('_lab_application',27,None),53:('_lab_lang_busy',20,'busy'),
         56:('_lab_locale_class',8,0),62:('_lab_languages',25,0),249:('_lab_guard_cell',9,9)})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in ranges.values())
    return '#define LAB_LANGUAGE 1\nstatic const uint64_t language_ranges[][3]={\n'+rows+'};\n'


def lines():
    return ['LIBKERNEL SB language 1 Darwin center, 4 observers removed, 8 unrelated or removed ignored',
            'LIBKERNEL SB language 4 callbacks, 4 main queue deliveries, 2 equal, 2 changed',
            'LIBKERNEL SB language NSLocale 8 preferred, 8 private, 1 initialization, 8 lists released']


def continuation(c,entry,result):
    need(result['following_calls'][0]['notification']==NAME,'Unexpected notification continuation')
    result['user_manager'].update(single_stop=152,multi_stop=152)
    result['notifications']=[result.pop('next_call'),*result.pop('following_calls')]
    for item in result['notifications']: item.update(executed=True,provider='relocated wrapper, local registry')
    result['locale']=dict(selectors=['preferredLanguages','_preferredLanguages'],executed=True,
                          source='controlled language lists')
    for i,s in [(153,'localDefaults'),(156,'bootDefaults')]:
        pc=entry+4*i
        stub=branch(pc,audit.u32(c.read(pc,4),0))
        x,y,z=struct.unpack('<3I',c.read(stub,12))
        need(x&0x9f00001f==0x90000001 and y&0xffc003ff==0x91000021 and z>>26==5 and
             audit.string(c.read(page(stub,x)+(y>>10&4095),128),0)==s,'Next defaults selector')
    result['next_sends']=['localDefaults','bootDefaults']


def verify_inputs(lab,report):
    """Substitute bytes only in the host reader, leaving the cache untouched."""
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['language'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Language source '+key,'Unexpected language control failure '+str(exc))
            else: raise AssertionError('Accepted changed language input '+key)
    print('PASS',len(report['language']),'altered language input ranges rejected')
