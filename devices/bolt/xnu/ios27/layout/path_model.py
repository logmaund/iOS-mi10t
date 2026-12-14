"""Bounded Foundation search paths and restore-identifier reads for 24A446."""
import hashlib,json,struct,subprocess
from inventory import audit
from frameworks import need
from entry_model import branch,page,resolve,export,OBJC
from method_index import method_lists,method_entries

FOUNDATION='/System/Library/Frameworks/Foundation.framework/Foundation'
SEARCH='_NSSearchPathForDirectoriesInDomains'
SUFFIX=['SpringBoard','SBLastRestoreIdentifier']
# A sibling ensures that the first lookup fails on the leaf, not on a parent.
FILES={
    'var/new/Library/SpringBoard/Sibling':b'no restore file here\n',
    'var/mobile/Library/SpringBoard/SBLastRestoreIdentifier':b'lab-restore',
    'var/other/Library/SpringBoard/SBLastRestoreIdentifier':'lab-restore-é\n'.encode(),
    'var/invalid/Library/SpringBoard/SBLastRestoreIdentifier':b'lab-\xc0\xaf',
}
PINS={
    'main':(281,'0ec39325a21c8d6eec8d330f3523ec998c86827a1f53020c53c1dda3f8c38d04'),
    'search':(36,'0c76c106d247c21ea846b831bce362246273060107c4bea8aed021f5ab06e1e8'),
    'first':(24,'da5a68300b74a854ca620fb356bd89b2d9945314899f3482c478932dd139981e'),
    'split':(67,'f124e1e0ccf2abfcd379195a88a54539092b414fcdbc6b9c7c72b90fada9eb63'),
    'join':(3,'fa71570d11fbd4cdc608c2b5e9fd8ddd45962a4da0b1b1c33fa340d20927dc7b'),
    'load':(21,'c8488c2b9af2c9fcb10ed89fb49039ac9145c7af6d8fe3b575b1742fac9fecf4'),
    'file':(84,'ecd01525444ecdac4ab1c8eb105718c989f4dc57ab7fac8a8f807fb39ddba370'),
    'equal':(66,'a97a754bc7604402cf06cbd9c0684496ebf7fc0ab1a6cef242032c36a1db6f82'),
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
        need(resolve(c,a,u(a))==addr,'Restore call '+sym)
        return addr
    def selector(pc,name):
        stub=target(pc)
        need(u(stub)&0x9f00001f==0x90000001 and u(stub+4)&0xffc003ff==0x91000021 and
             u(stub+8)>>26==5 and string(pair(stub))==name,'Restore selector '+name)
    ranges,b={},{}
    def code(key,addr):
        count,digest=PINS[key]
        raw=c.read(addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,'Restore source '+key)
        ranges[key]=[addr,len(raw),audit.mix(audit.SEED,raw)]
        b[key]=struct.unpack('<%dI'%count,raw)
        return addr
    main=code('main',report['sb_entry']['entry'])
    with c.base.open('rb') as f:
        f.seek(464)
        strings=low+q(low+struct.unpack('<Q',f.read(8))[0]+48)
    def ro(cls): return ptr(cls+32)&~7
    def methods(cls):
        return {string(strings+s):t+16+i*12+delta
                for _,t in method_lists(c,ptr(ro(cls)+32),len(c.images))
                for i,(s,_,delta) in enumerate(struct.iter_unpack('<IIi',method_entries(c,t)))}
    search=code('search',call(main+201*4,FOUNDATION,SEARCH))
    need(pair(search+24,8)==pair(search+120),'Search token')
    ns=ptr(pair(main+196*4,8))
    array=ptr(pair(search+52,8))
    for cls,name in [(ns,'NSString'),(array,'NSArray')]:
        need(string(ptr(ro(cls)+24))==name,'Path class '+name)
    first=code('first',methods(array)['firstObject'])
    need(not q(pair(first+20)),'Array instrumentation')
    split=code('split',methods(ns)['pathComponents'])
    join=code('join',methods(ptr(ns))['pathWithComponents:'])
    need(string(ptr(ro(pair(join))+24))=='NSPathStore2','Concrete path class')
    load=code('load',methods(ptr(ns))['stringWithContentsOfFile:encoding:error:'])
    read=code('file',methods(ns)['initWithContentsOfFile:encoding:error:'])
    need(string(ptr(ro(ptr(pair(read+152,8)))+24))=='NSData','File byte provider')
    guard=ptr(pair(main+48,8))
    for pc in (split+28,split+220,read+40,read+72,read+292):
        need(ptr(pair(pc,8))==guard,'Path stack guard')
    equal=code('equal',methods(ptr(pair(main+162*4,8)))['isEqual:'])
    need(string(ptr(ptr(ptr(pair(main+241*4,8)))+16))=='NSCocoaErrorDomain','Restore error domain')
    literal=pair(main+210*4)
    need(q(literal+8)==2 and [string(ptr(ptr(ptr(literal+16)+i*8)+16)) for i in (0,1)]==SUFFIX,
         'Restore file path')
    for i,name in [(204,'firstObject'),(207,'pathComponents'),(212,'arrayByAddingObjectsFromArray:'),
                   (217,'pathWithComponents:'),(230,'stringWithContentsOfFile:encoding:error:'),
                   (238,'domain'),(244,'isEqualToString:'),(247,'code'),(272,'isEqualToString:'),(276,'isEqual:')]:
        selector(main+4*i,name)
    for i in (202,205,208,213,218,231,239,254,264):
        call(main+i*4,OBJC,'_objc_claimAutoreleasedReturnValue')
    for i in (220,221,222,223): call(main+i*4,OBJC,'_objc_release_x'+str(243-i))
    call(main+234*4,OBJC,'_objc_retain_x8')
    selector(first+40,'count')
    selector(first+80,'objectAtIndex:')
    selector(split+44,'length')
    selector(split+180,'getCharacters:range:')
    selector(join+8,'pathWithComponents:')
    selector(load+48,'initWithContentsOfFile:encoding:error:')
    selector(read+192,'_readBytesFromPath:maxLength:bytes:length:didMap:options:reportProgress:error:')
    selector(read+240,'initWithBytesNoCopy:length:encoding:freeWhenDone:')
    for i,name in [(20,'majorBuildNumber'),(25,'majorBuildLetterString'),(30,'isEqualToString:'),
                   (34,'minorBuildLetterString'),(39,'isEqualToString:'),(43,'minorBuildNumber')]:
        selector(equal+4*i,name)
    return ranges,b


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['paths'],'Restore inputs changed')
    base=arch=='baseline'
    trap,nop=0xd4200000,0xd503201f
    def frame(key,ret):
        w=list(b[key])
        if base:
            need(w[0]==0xd503237f and w[ret] in (0xd50323ff,0xd65f0fff),'Path frame '+key)
            w[0]=nop
            w[ret]=0xd65f03c0 if w[ret]==0xd65f0fff else nop
        return w
    main,calls,refs=parts['_lab_sb_prefix']
    need(len(main)==196,'Restore entry boundary')
    w=[*main,*b['main'][196:]]
    calls.update({201:SEARCH,204:'_lab_first',207:'_lab_components',212:'_lab_append',217:'_lab_join',
                  220:'_lab_pdrop23',221:'_lab_pdrop22',222:'_lab_pdrop21',223:'_lab_pdrop20',
                  230:'_lab_file_string',234:'_lab_phold8',238:'_lab_domain',244:'_lab_domain_equal',
                  247:'_lab_code',249:'_lab_pdrop19',253:'_lab_path_log',257:'_lab_log_disabled',
                  262:'_lab_pdrop19',263:'_lab_path_log',267:'_lab_log_disabled',269:'_lab_pdrop19',
                  272:'_lab_restore_equal',276:'_lab_build_equal',280:'_lab_same_boot'})
    for i in (202,205,208,213,218,231,239,254,264): calls[i]='_lab_phold'
    # No system logging. Trap instead of entering either out-of-slice log body.
    w[259:262]=[trap]*3
    w[268]=0x35000000|((260-268)&0x7ffff)<<5
    # Both original mismatch branches land at the checkpoint at 281.
    w[280]=0x94000000
    refs.update({196:('_lab_text_class',25,'path_text'),210:('_lab_suffix',2,None),
                 241:('_lab_domain_cell',8,8)})
    parts['_lab_sb_prefix']=(w,calls,refs)
    search=frame('search',29)
    search[13:24]=[trap]*11  # alternate compatibility copy policy unsupported
    parts[SEARCH]=(search,{4:'_lab_search_user',24:'_lab_phold19',25:'_lab_preturn',34:'_lab_search_once'},
        {6:('_lab_search_token',8,8),10:('_lab_search_flags',8,'search_flags'),
         30:('_lab_search_token',0,None),32:('_lab_search_block',1,None)})
    first=frame('first',23)
    if base: first[16]=nop
    first[8]=0xb5000008|((24-8)<<5)  # instrumentation is disabled
    parts['_lab_first']=([*first,trap],{10:'_lab_path_count',20:'_lab_path_index'},
                         {5:('_lab_array_observer',8,None)})
    split=frame('split',65)
    # The caller bounds input to 95 ASCII characters. No page-sized stack probe
    # or heap path is needed. Reject any attempt to take the long-string branch.
    split[20:24]=[nop]*4
    split[34:41]=[trap]*7
    split[53]=split[66]=trap
    parts['_lab_components']=(split,{11:'_lab_path_length',32:'_lab_path_zero',45:'_lab_get_chars',
                                     48:'_lab_split_chars'},
                              {7:('_lab_guard_cell',8,8),55:('_lab_guard_cell',9,9)})
    parts['_lab_join']=(b['join'],{2:'_lab_join_components'},{0:('_lab_path_store',0,None)})
    parts['_lab_file_string']=(frame('load',16),{8:'_lab_file_alloc',12:'_lab_file_init',20:'_lab_preturn'},{})
    file=frame('file',82)
    file[17:36]=[trap]*19  # no NSURL initialization
    file[83]=trap
    parts['_lab_file_init']=(file,{15:'_lab_is_url',48:'_lab_path_bytes',54:'_lab_file_empty',
                                  60:'_lab_decode',63:'_lab_discard_bytes',68:'_lab_encoding_error',
                                  70:'_lab_pdrop19'},
                            {10:('_lab_guard_cell',8,8),38:('_lab_data_class',8,0),73:('_lab_guard_cell',9,9)})
    parts['_lab_build_equal']=(frame('equal',65),
        {7:'_lab_vhold2',12:'_lab_version_class',15:'_lab_version_kind',17:'_lab_vhold19',
         20:'_lab_vmajorBuildNumber',25:'_lab_vmajorBuildLetterString',26:'_lab_vhold',
         30:'_lab_letter_equal',34:'_lab_vminorBuildLetterString',35:'_lab_vhold',39:'_lab_letter_equal',
         43:'_lab_vminorBuildNumber',56:'_lab_vdrop23',57:'_lab_vdrop22',58:'_lab_vdrop20',59:'_lab_vdrop19'},
        {})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in ranges.values())
    return '#define LAB_PATHS 1\nstatic const uint64_t path_ranges[][3]={\n'+rows+'};\n'


def lines():
    return ['LIBKERNEL SB paths 4 Library searches, 4 component joins, 1 initialization',
            'LIBKERNEL SB paths SBLastRestoreIdentifier 4 opens, 3 closes, 2 UTF-8 reads',
            'LIBKERNEL SB paths Cocoa 260 missing 1, 261 encoding 1, 1 identifier and build match']


def continuation(c,entry,result):
    search=result.pop('next_call')
    need(search['symbol']==SEARCH and result['restore_path']['components']==SUFFIX,'Restore continuation')
    result['user_manager'].update(single_stop=281,multi_stop=281)
    result['directory_search']=dict(search,executed=True,provider='controlled guest user Library roots')
    result['restore_path'].update(executed=True,files=list(FILES),provider='guest APFS files')
    pc=entry+293*4
    stub=branch(pc,audit.u32(c.read(pc,4),0))
    x,y=struct.unpack('<II',c.read(stub,8))
    need(audit.string(c.read(page(stub,x)+(y>>10&4095),96),0)=='defaultManager','Next file manager')
    jump=entry+280*4
    resume=branch(jump,audit.u32(c.read(jump,4),0))
    need(resume==entry+1254*4 and resolve(c,resume,audit.u32(c.read(resume,4),0))==
         export(c,OBJC,'_objc_release_x21'),'Matching restore cleanup')
    result['restore_branches']=dict(mismatch=dict(word=281,executed=False,next_send='defaultManager'),
                                    match=dict(word=1254,executed=False,next_call='_objc_release_x21'))


def verify_inputs(lab,work,report):
    from unittest.mock import patch
    read=audit.Cache.read
    for key,(address,size,_) in report['paths'].items():
        def changed(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            return bytes([data[0]^1])+data[1:]
        with patch.object(audit.Cache,'read',changed):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc)=='Restore source '+key,'Unexpected restore control failure '+str(exc))
            else: raise AssertionError('Accepted changed path input '+key)
    for arch in ('baseline','experimental'):
        vm=work/arch/'vm'
        image=vm/'root.img'
        listing=subprocess.check_output(['7zz','l','-tapfs','-slt',image],text=True)
        names=[line[7:] for line in listing.splitlines() if line.startswith('Path = var/')
               and '/SpringBoard/' in line]
        need(sorted(names)==sorted(FILES),'Unexpected restore files on guest APFS')
        for path,data in FILES.items():
            content=subprocess.check_output(['7zz','x','-tapfs','-so',image,path])
            need((vm/'fixtures/data'/path).read_bytes()==data==content,'Restore fixture '+path)
    print('PASS both guest path fixtures and',len(report['paths']),'altered path input ranges rejected')
