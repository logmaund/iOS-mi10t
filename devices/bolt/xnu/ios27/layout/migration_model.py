"""Pinned 24A446 container providers and persistent image cache cleanup."""
import hashlib, json, struct
from inventory import audit
from frameworks import need
from entry_model import branch, page, resolve, export
from method_index import method_lists, method_entries
from path_model import FOUNDATION, SEARCH
import restore_model

PINS={
    'main':(801,'288e9ae85bbc7b78e816199c6143f1341b747443af2ee6e7414b77631da871c4'),
    'factory':(12,'4f67c6b440015beb84b84c893de76afc0dd2045ec77a8a4767a2a19e22c26558'),
    'sysfactory':(12,'3a95288ec7735e4430f1121bd89558608e0ef791bdc8809fc0ad06f27dd0818c'),
    'current':(32,'963358673bd6695d22777254961737c721b230e0fbf2692970f845abed788d7b'),
    'system':(21,'b316affeffd20803e1a36340c0329fe023f9ae59529dd8df98e8ccefff600051'),
    'urls':(28,'b453266018970f0ca7d797edabb05a298d09dd61d675c5782915a3e96f8cd0ff'),
    'remove':(5,'81f4216f6828158373699b2d3b88d6b72a072cde5cdaf4fddbd5e8b0300e40ec'),
    'init':(33,'48fdd99255dccba5b0027da6403bd0ac60eb166c5518895efd4b558a5d97e96d'),
    'options':(26,'b4db79760bce20754495f2fda9a699df0738bb65a6724b95bbdd76dba4d372fc'),
    'image':(52,'0557bd73be888f0406299255d2f443831b2b3e5d29801c56780ee8a5ac0b9655'),
    'once':(5,'6885d707f1a84067270279905c26feb0f4342815a09b522c0f8b572924aec77c'),
    'clear':(88,'451f778e75dd0b2bdea9ff1da9a4bd97bb33f1d2407f44c9575a841e2a4dedb8'),
    'create':(2,'eaf94fae373730df8a6b04eb1852e98afe3af0ad00b4b759c6fafb2e07e7968f'),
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
    def selector(pc,name):
        stub=target(pc)
        need(u(stub)&0x9f00001f==0x90000001 and u(stub+4)&0xffc003ff==0x91000021 and
             u(stub+8)>>26==5 and string(pair(stub))==name,'Migration selector '+name)
    with c.base.open('rb') as f:
        f.seek(464)
        strings=low+q(low+struct.unpack('<Q',f.read(8))[0]+48)
    def ro(cls): return ptr(cls+32)&~7
    def methods(cls):
        return {string(strings+s):t+16+i*12+delta
                for _,t in method_lists(c,ptr(ro(cls)+32),len(c.images)) if u(t)==0xe000000f
                for i,(s,_,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(c,t)))}
    def named(pc,name):
        cls=ptr(pair(pc,8))
        need(string(ptr(ro(cls)+24))==name,'Migration class '+name)
        return cls
    ranges,b={},{}
    def code(key,addr):
        count,digest=PINS[key]
        raw=c.read(addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,'Migration source '+key)
        ranges[key]=[addr,len(raw),audit.mix(audit.SEED,raw)]
        b[key]=struct.unpack('<%dI'%count,raw)
        return addr
    main=code('main',report['sb_entry']['entry'])
    fm=methods(named(main+291*4,'NSFileManager'))
    factory=methods(ptr(named(main+445*4,'BSPathProviderFactory')))
    cur='pathProviderForCurrentContainer'
    sys='pathProviderForSystemContainerForCurrentProcess'
    first=code('factory',factory[cur])
    second=code('sysfactory',factory[sys])
    current=code('current',methods(named(first+12,'BSCurrentContainerPathProvider'))['cachesPath'])
    system=code('system',methods(named(second+12,'BSSystemContainerForCurrentProcessPathProvider'))['cachesPath'])
    need(resolve(c,current+40,u(current+40))==export(c,FOUNDATION,SEARCH),'Caches search')
    selector(current+52,'firstObject')
    selector(current+72,'fileURLWithPath:')
    selector(system+16,'libraryPath')
    selector(system+36,'URLByAppendingPathComponent:')
    enum='enumeratorAtURL:includingPropertiesForKeys:options:errorHandler:'
    urls=code('urls',fm[enum])
    selector(urls+72,'initWithURL:includingPropertiesForKeys:options:errorHandler:')
    selector(code('remove',fm['removeItemAtURL:error:'])+8,'removeItemAt:error:')
    mkdir='createDirectoryAtPath:withIntermediateDirectories:attributes:error:'
    selector(code('create',fm[mkdir])+4,mkdir)
    image=named(main+793*4,'SBFMappedImageCache')
    parent=ptr(image+8)
    remove='removeAllImagesWithCompletion:'
    get='systemAppPersistenteCache'
    need(string(ptr(ro(parent)+24))=='BSUIMappedImageCache' and remove not in methods(image),'Cache inheritance')
    init=code('init',methods(parent)['initWithUniqueIdentifier:'])
    options=named(init+32,'BSUIMappedImageCacheOptions')
    setup=code('options',methods(ptr(options))['optionsWithContainerPathProvider:'])
    need(u(ro(image)+8)==64 and u(ro(options)+8)==16 and
         named(init+40,'BSPathProviderFactory')==ptr(pair(main+445*4,8)),'Persistent options layout')
    selector(init+48,cur)
    selector(init+68,'optionsWithContainerPathProvider:')
    selector(init+96,'initWithUniqueIdentifier:options:')
    need(ptr(pair(resolve(c,setup+60,u(setup+60))))==export(c,restore_model.OBJC,'_objc_storeStrong'),
         'Options provider store')
    getter=code('image',methods(ptr(image))[get])
    once=code('once',target(getter+128))
    clear=code('clear',methods(parent)[remove])
    need(pair(once)==pair(getter+56,8) and ptr(pair(once+8)+16)==getter+136 and
         pair(getter+72,8)==pair(getter+172,8) and pair(clear+100)==clear+188 and
         q(pair(clear+92)+8)==48 and q(pair(clear+76,8))==0xc0000000,'Cache blocks')
    need(string(ptr(ptr(ptr(pair(main+473*4,8)))+16))=='NSURLIsDirectoryKey','Directory key')
    for addr,name in [(main+489*4,'sharedimagecache'),(system+28,'Caches'),(getter+160,'Persistent')]:
        literal=pair(addr)
        need(q(literal+24)==len(name) and string(ptr(literal+16))==name,'Cache literal '+name)
    for i,name in [(447,cur),(452,sys),(506,'cachesPath'),(551,enum),(582,'getResourceValue:forKey:error:'),
                   (592,'boolValue'),(595,'pathExtension'),(599,'isEqualToString:'),
                   (608,'removeItemAtURL:error:'),(795,get),(799,remove)]:
        selector(main+4*i,name)
    for i,name in [(55,'removeAllObjects'),(58,'removeAllObjects'),(66,'removeItemAtPath:error:'),(73,mkdir)]:
        selector(clear+4*i,name)
    selector(getter+40,'isFrontBoard')
    selector(getter+168,'initWithUniqueIdentifier:')
    return ranges,b


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['migration'],'Migration inputs changed')
    base=arch=='baseline'
    trap,nop=0xd4200000,0xd503201f
    def frame(key,ret,end=None):
        w=list(b[key][:end])
        if base:
            need(w[0]==0xd503237f and w[ret] in (0xd50323ff,0xd65f0fff),'Migration frame '+key)
            w[0]=nop
            w[ret]=0xd65f03c0 if w[ret]==0xd65f0fff else nop
        return w
    prior,calls,refs=parts['_lab_sb_prefix']
    need(len(prior)==446 and calls.pop(445)=='_lab_same_boot','Matching restore shortcut')
    # Both ADRPs at 431 and 791 prepare x20 for the next, unexecuted user lookup.
    # Record the selected branch there. The match shortcut stores x21 as before.
    w=[*prior[:431],*b['main'][431:],0x14000003,prior[444],prior[445]]
    w[280]=0x14000000|(802-280)
    w[431]=w[791]=0x94000000
    calls.pop(442)
    # Disable cold log formatting and trap exceptions. Keep all level tests.
    for i,j in [(439,441),(620,634),(640,659),(665,690),(703,720),(745,776)]:
        w[i:j]=[trap]*(j-i)
    for i in (502,574): w[i]=trap
    w[790]=0x35000000|(((775-790)&0x7ffff)<<5)
    for i in (477,481,483,484,485,486,491,492,493): w[i]=nop
    if base: w[532]=w[538]=nop
    calls.update({447:'_lab_current_factory',452:'_lab_system_factory',460:'_lab_provider_array',
                  470:'_lab_enumerate',506:'_lab_caches_url',524:'_lab_property_array',
                  544:'_lab_mig_hold25',551:'_lab_fm_urls',558:'_lab_mig_hold22',
                  563:'_lab_enumerate',582:'_lab_resource',592:'_lab_is_dir',595:'_lab_extension',
                  599:'_lab_extension_equal',608:'_lab_fm_remove_url',724:'_lab_enumerate',
                  780:'_lab_enumerate',784:'_lab_mig_drop8',791:'_lab_legacy',795:'_lab_image_get',
                  796:'_lab_image_hold',799:'_lab_image_clear',800:'_lab_image_drop19',803:'_lab_same_boot'})
    for sym,indices in {
        'path_log':[433,509,613,634,659,785], 'phold':[434,510,614,635,660,786],
        'migration_log':[437,516,618,638,663,691,736,789],
        'mig_hold':[448,453,461,507,525,552,596], 'mig_hold8':[585,588,611],
        'mig_drop19':[464,554,698,728,729,738], 'mig_drop21':[463],
        'mig_drop24':[601], 'mig_drop25':[739], 'mig_drop28':[697],
        'pdrop19':[518,792], 'pdrop24':[693], 'pdrop25':[696],
    }.items():
        for i in indices: calls[i]='_lab_'+sym
    # x25 is the logging object on the skip path and nil NSError on success.
    refs.update({445:('_lab_factory_class',20,'factories'),456:('_lab_array_class',8,0),
                 473:('_lab_key_cell',8,8),487:('_lab_block_flags',8,'flags8'),
                 489:('_lab_cache_extension',20,None),520:('_lab_array_class',8,0),
                 528:('_lab_stack_class',16,16),536:('_lab_enum_error',16,None),
                 540:('_lab_descriptor',8,None),793:('_lab_image_class',8,0)})
    parts['_lab_sb_prefix']=(w,calls,refs)
    for key,kind in [('factory','current'),('sysfactory','system')]:
        parts['_lab_'+kind+'_factory']=(frame(key,7),{5:'_lab_provider_new',11:'_lab_identity'},
                                        {3:('_lab_'+kind+'_class',8,0)})
    parts['_lab_current_path']=(frame('current',27),
        {10:SEARCH,11:'_lab_phold',13:'_lab_first',14:'_lab_phold',18:'_lab_file_url',
         19:'_lab_identity',21:'_lab_pdrop20',22:'_lab_pdrop19',31:'_lab_identity'},
        {5:('_lab_url_class',8,21)})
    parts['_lab_system_path']=(frame('system',16),
        {4:'_lab_system_library',5:'_lab_mig_hold',9:'_lab_append_caches',10:'_lab_identity',
         12:'_lab_mig_drop19',20:'_lab_identity'},{7:('_lab_cache_component',2,None)})
    parts['_lab_fm_urls']=([*frame('urls',23),trap],
        {13:'_lab_urls_alloc',18:'_lab_urls_init',27:'_lab_identity'},{11:('_lab_url_enum_type',0,None)})
    parts['_lab_fm_remove_url']=(b['remove'],{2:'_lab_remove_directory'},{})
    parts['_lab_fm_create']=(b['create'],{1:'_lab_create_directory'},{})
    getter=frame('image',23,34)
    getter[30]=trap
    parts['_lab_image_get']=(getter,{10:'_lab_frontboard',27:'_lab_identity',32:'_lab_image_once'},
        {7:('_lab_front_cell',21,21),14:('_lab_image_token',8,8),18:('_lab_persistent',8,0)})
    parts['_lab_image_init']=(frame('init',32),
        {6:'_lab_name_hold',12:'_lab_current_factory',13:'_lab_mig_hold',17:'_lab_options',
         18:'_lab_options_hold',20:'_lab_mig_drop22',24:'_lab_image_configure',
         26:'_lab_options_drop21',27:'_lab_name_drop19'},
        {8:('_lab_options_class',8,21),10:('_lab_factory_class',8,0)})
    parts['_lab_options']=(frame('options',21),
        {7:'_lab_mig_hold20',10:'_lab_options_new',15:'_lab_provider_store',
         16:'_lab_mig_drop19',25:'_lab_identity'},{})
    make=list(b['image'][34:])
    if base: make[0]=make[13]=nop
    parts['_lab_image_make']=(make,{5:'_lab_image_alloc',8:'_lab_image_init',17:'_lab_release_previous'},
        {3:('_lab_image_class',8,0),6:('_lab_persistent_name',2,None),9:('_lab_persistent',8,'replace')})
    parts['_lab_image_once']=(b['once'],{4:'_lab_once_image'},
        {0:('_lab_image_token',0,None),2:('_lab_image_block',1,None)})
    clear=frame('clear',42,43)
    if base: clear[17]=clear[27]=nop
    parts['_lab_image_clear']=(clear,
        {7:'_lab_nil_completion',10:'_lab_check_queue',30:'_lab_hold_nil19',34:'_lab_image_enqueue',
         36:'_lab_mig_drop8',37:'_lab_mig_drop19'},
        {13:('_lab_stack_class',16,16),19:('_lab_block_flags',9,'flags'),
         23:('_lab_image_desc',9,None),25:('_lab_image_invoke',16,None)})
    invoke=list(b['clear'][47:])
    if base: invoke[0]=invoke[36]=nop
    invoke[31]=trap  # SpringBoard requests no completion callback.
    parts['_lab_image_invoke']=(invoke,
        {8:'_lab_memory_clear',11:'_lab_memory_clear',14:'_lab_fresh_manager',
         19:'_lab_fm_remove',26:'_lab_fm_create',40:'_lab_fresh_release'},
        {12:('_lab_fm_class',8,0)})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    return restore_model.header(ranges).replace('LAB_RESTORE','LAB_MIGRATION').replace('restore_ranges','migration_ranges')


def lines():
    return [restore_model.lines()[0],
            'LIBKERNEL SB restore 3 cache scans, 6 batches, 69 entries, 345 prefix checks',
            restore_model.lines()[2],
            'LIBKERNEL SB migration 2 providers, 2 URLs, 21 entries, 2 directory removals',
            'LIBKERNEL SB migration 1 current provider for Persistent, 1 options store released',
            'LIBKERNEL SB migration 3 image requests, 1 initialization, 3 queued, 3 drained',
            'LIBKERNEL SB migration 6 memory clears, 3 disk resets, 1 matching boot untouched']


def continuation(c,entry,result):
    info=result['restore_continuations']
    info.update(executed=True,stop=801,providers=['current','system'],extension='sharedimagecache',
                image='Persistent',owner='BSUIMappedImageCache',queue='guest main lane')
    for item in info['selectors']:
        item['executed']=item['word']<801
    def word(i): return audit.u32(c.read(entry+4*i,4),0)
    def ptr(a): return c.maps[0][0]+(struct.unpack('<Q',c.read(a,8))[0]&0x3ffffffff)
    need(word(801)==0xf947f280,'Next user lookup')
    def owner(i,load):
        addr=page(entry+i*4,word(i))+8*(word(load)>>10&4095)
        return audit.string(c.read(ptr((ptr(ptr(addr)+32)&~7)+24),96),0)
    users=owner(431,801)
    wallpaper=owner(810,811)
    need(users==owner(791,801)=='UMUserManager' and wallpaper=='PBUIWallpaperCache','Next cache owners')
    pending={802:'sharedManager',805:'isMultiUser',808:'isLoginSession',
             812:'wallpaperCache',816:'removeEverythingWithCompletion:'}
    for i,name in pending.items():
        stub=branch(entry+4*i,word(i))
        x,y,z=struct.unpack('<3I',c.read(stub,12))
        need(x&0x9f00001f==0x90000001 and y&0xffc003ff==0x91000021 and z>>26==5 and
             audit.string(c.read(page(stub,x)+(y>>10&4095),96),0)==name,'Next cache selector '+name)
    result['wallpaper']={'executed':False,'owners':[users,wallpaper],
                         'selectors':[dict(word=i,selector=name) for i,name in pending.items()]}


def verify_inputs(lab,report):
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['migration'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Migration source '+key,'Unexpected migration failure '+str(exc))
            else: raise AssertionError('Accepted changed migration input '+key)
    print('PASS',len(report['migration']),'altered migration ranges rejected')
