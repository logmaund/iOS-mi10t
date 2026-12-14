"""Build a closed, relocated entry-prefix experiment for the pinned private inputs."""
import hashlib, json, struct, subprocess
from inventory import audit, SB, SB_SHA
from frameworks import need

MAIN='4f111ae575b80542a6f8e6b93fb8813e7d347b269726a2fa477885044b9ade8c'
LOG='c00e981142af7d1ecfe66f4b24893fb2bfdb92fd1f0ec0f11cc3705c41ea97d4'
OBJC='/usr/lib/libobjc.A.dylib'
TRACE='/usr/lib/system/libsystem_trace.dylib'
EVENT=b'SB_STARTUP_PRE_APP_INSTANTIATION\0'


def export(cache,lib,name):
    trie=cache.trie(lib)
    pos=0
    while True:
        size,p=audit.uleb(trie,pos)
        if not name:
            terminal=audit.cut(trie,p,size)
            flags,q=audit.uleb(terminal,0)
            off,q=audit.uleb(terminal,q)
            need(not flags&0x1b and q==size,'Expected regular export')
            return cache.images[lib]+off
        p+=size
        count=trie[p]
        p+=1
        for _ in range(count):
            label=audit.string(trie,p)
            target,p=audit.uleb(trie,p+len(label.encode())+1)
            if label and name.startswith(label):
                need(0<target<len(trie) and target!=pos,'Unexpected export trie edge')
                name=name[len(label):]
                pos=target
                break
        else: raise ValueError('Missing startup export '+name)


def page(pc,word):
    delta=(word>>29&3)|(word>>5&0x7ffff)<<2
    return (pc&~4095)+(((delta^0x100000)-0x100000)<<12)


def branch(pc,word):
    return pc+(((word&0x3ffffff)^0x2000000)-0x2000000)*4


def resolve(cache,pc,word):
    target=branch(pc,word)
    a,b,c=struct.unpack('<3I',cache.read(target,12))
    if a&0x9f00001f==0x90000010 and b&0xffc003ff==0x91000210 and c==0xd61f0200:
        return page(target,a)+(b>>10&4095)
    return target


def inputs(lab,work,report):
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    data=(work/'private'/SB).read_bytes()
    need(hashlib.sha256(data).hexdigest()==SB_SHA,'Unexpected launcher')
    off=32
    entries=[]
    for _ in range(audit.u32(data,16)):
        cmd,size=struct.unpack_from('<II',data,off)
        if cmd==0x80000028: entries.append(struct.unpack_from('<Q',data,off+8)[0])
        off+=size
    need(entries==[1384] and audit.u32(data,entries[0])==0x14000001,'Unexpected launcher branch')
    sb=report['roots'][0]
    entry=export(cache,sb,'_SBSystemAppMain')
    log=export(cache,sb,'_SBLogTelemetrySignposts')
    main=cache.read(entry,47*4)
    helper=cache.read(log,17*4)
    need(hashlib.sha256(main).hexdigest()==MAIN and hashlib.sha256(helper).hexdigest()==LOG,
         'Review changed SpringBoard code before building')
    words=struct.unpack('<47I',main)
    tail=struct.unpack('<17I',helper)
    targets={19:(sb,'_SBLogTelemetrySignposts'),20:(OBJC,'_objc_claimAutoreleasedReturnValue'),
             22:(TRACE,'_os_signpost_enabled'),36:(TRACE,'__os_signpost_emit_with_name_impl'),
             37:(OBJC,'_objc_release_x19'),44:('/usr/lib/system/libsystem_kernel.dylib','_kdebug_trace'),
             45:(OBJC,'_objc_autoreleasePoolPush')}
    for i,(lib,name) in targets.items():
        need(resolve(cache,entry+i*4,words[i])==export(cache,lib,name),'Unexpected branch '+name)
    need(resolve(cache,log+36,tail[9])==export(cache,OBJC,'_objc_retainAutoreleaseReturnValue'),
         'Unexpected return helper')
    def literal(i):
        return page(entry+4*i,words[i])+(words[i+1]>>10&4095)
    need(literal(25)==cache.images[sb] and cache.read(literal(27),len(EVENT))==EVENT and
         cache.read(literal(29),1)==b'\0','Signpost data mismatch')
    info=dict(entry=entry,log=log,main=audit.mix(audit.SEED,main),helper=audit.mix(audit.SEED,helper),
              launcher=entries[0],event=EVENT[:-1].decode())
    return info,audit.u32(data,entries[0]),words,tail,cache.read(literal(25),32)


# Change PC-relative references only. All other instructions, including
# conditional branches and the helper's once fast path, stay byte exact.
CALLS={19:'_lab_sb_log',20:'_objc_claimAutoreleasedReturnValue',22:'_lab_signpost_enabled',
       36:'_lab_signpost_emit',37:'_objc_release_x19',44:'_lab_kdebug_trace',45:'_objc_autoreleasePoolPush'}
LOG_CALLS={9:'_objc_retainAutoreleaseReturnValue',13:'_lab_init_log'}
DATA={12:('_lab_guard_cell',8,8),25:('_lab_image_header',0,None),
      27:('_lab_event_name',4,None),29:('_lab_empty_format',5,None)}
LOG_DATA={0:('_lab_once_token',8,8),4:('_lab_log_value',8,0)}


def assembly(values):
    info,launcher,main,helper,header=values
    def emit(words,calls,data):
        lines=[f'.long {w:#x}' for w in words]
        for i,target in calls.items():
            lines[i]=('bl ' if words[i]>>31 else 'b ')+target
        for i,(symbol,reg,load) in data.items():
            lines[i]=f'adrp x{reg}, {symbol}@PAGE'
            lines[i+1]=(f'add x{reg}, x{reg}, {symbol}@PAGEOFF' if load is None else
                        f'ldr x{load}, [x{reg}, {symbol}@PAGEOFF]')
        return '\n'.join(lines)
    # Return to the harness after the pool token is stored. Check the frame
    # before restoring the exact callee-saved register set and stack pointer.
    return f""".text
.p2align 2
.globl _lab_sb_start
_lab_sb_start:
.long {launcher:#x}
.globl _lab_sb_prefix
_lab_sb_prefix:
{emit(main,CALLS,DATA)}
.globl _lab_sb_stop
_lab_sb_stop:
ldr x0, [sp, #80]
ldr x1, [x29, #-120]
ldr w2, [sp, #92]
ldr x3, [sp, #96]
bl _lab_pool_checkpoint
add sp, sp, #1632
ldp x29, x30, [sp, #96]
ldp x20, x19, [sp, #80]
ldp x22, x21, [sp, #64]
ldp x24, x23, [sp, #48]
ldp x26, x25, [sp, #32]
ldp x28, x27, [sp, #16]
ldp d9, d8, [sp], #112
autibsp
ret
.globl _lab_sb_log
_lab_sb_log:
{emit(helper,LOG_CALLS,LOG_DATA)}
.section __TEXT,__const
.p2align 3
.globl _lab_image_header
_lab_image_header:
.byte {','.join(map(str,header))}
.globl _lab_event_name
_lab_event_name:
.asciz "{info['event']}"
.globl _lab_empty_format
_lab_empty_format:
.byte 0
"""


def lines(info):
    return ['LIBKERNEL SB entry 47 instructions, log helper 17, source digests {main} {helper}'.format(**info),
            'LIBKERNEL SB relocated prefix, project logging, 2 calls 1 initialization 2 claims',
            'LIBKERNEL SB {event} enabled 1 disabled 1, 2 trace calls'.format(**info),
            'LIBKERNEL SB first pool reached twice, drained, returned to harness before first class load']



def verify_binary(lab,binary,values):
    _,launcher,main,helper,header=values
    output=subprocess.check_output([lab/'bin/llvm-nm','--defined-only',binary],text=True)
    symbols={row[-1]:int(row[0],16) for line in output.splitlines() if len(row:=line.split())==3}
    data=binary.read_bytes()
    def section(name,n):
        addr=symbols[name]
        at=32
        for _ in range(audit.u32(data,16)):
            cmd,size=struct.unpack_from('<II',data,at)
            need(size>=8 and at+size<=len(data),'Load command')
            if cmd==25 and data[at+8:at+24].rstrip(b'\0')==b'__TEXT':
                count=audit.u32(data,at+64)
                need(72+80*count==size,'Text sections')
                for off in range(at+72,at+size,80):
                    va,span,fileoff=struct.unpack_from('<QQI',data,off+32)
                    if va<=addr and addr+n<=va+span:
                        return audit.cut(data,fileoff+addr-va,n)
            at+=size
        raise ValueError('Startup symbol outside text '+name)
    need(section('_lab_image_header',32)==header and
         section('_lab_event_name',len(EVENT))==EVENT and section('_lab_empty_format',1)==b'\0',
         'Changed startup data')
    need(audit.u32(section('_lab_sb_start',4),0)==launcher and
         symbols['_lab_sb_start']+4==symbols['_lab_sb_prefix'] and
         symbols['_lab_sb_prefix']+len(main)*4==symbols['_lab_sb_stop'],'Prefix boundary')
    def check(name,words,calls,refs):
        a=symbols[name]
        raw=section(name,4*len(words))
        def validate(actual):
            for i,word in enumerate(actual):
                pc=a+i*4
                if i in calls:
                    need(word>>26==words[i]>>26 and branch(pc,word)==symbols[calls[i]],'Call binding')
                elif i in refs:
                    sym,reg,load=refs[i]
                    op=actual[i+1]
                    need((word&0x9f00001f)==(0x90000000|reg),'Page register')
                    base=(0x91000000|reg<<5|reg) if load is None else (0xf9400000|reg<<5|load)
                    need(op&~(4095<<10)==base,'Data reference')
                    scale=1 if load is None else 8
                    need(page(pc,word)+(op>>10&4095)*scale==symbols[sym],'Data binding')
                elif i-1 not in refs:
                    need(word==words[i],'Changed startup instruction')
        actual=list(struct.unpack('<%dI'%len(words),raw))
        validate(actual)
        for i in range(len(actual)):
            changed=actual.copy()
            changed[i]^=1
            try: validate(changed)
            except ValueError: continue
            raise AssertionError((name,i,'Altered instruction accepted'))
    check('_lab_sb_prefix',main,CALLS,DATA)
    check('_lab_sb_log',helper,LOG_CALLS,LOG_DATA)


def verify_entry(lab,work,report):
    values=inputs(lab,work,report)
    need(values[0]==report['sb_entry'],'Entry manifest')
    for arch in ('baseline','experimental'):
        build=work/arch/'build'
        need((build/'entry_path.s').read_text()==assembly(values),'Generated startup source')
        verify_binary(lab,build/'dyld',values)
    static=next_messages(lab,work,report)
    (work/'next-messages.json').write_text(json.dumps(static,indent=2)+'\n')
    print('PASS entry bindings and original instructions, 128 altered words rejected')


def next_messages(lab,work,report):
    """Static evidence only, starting at the first instruction beyond the stop."""
    import csv
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    def rows(name):
        with (work/(name+'-index.tsv')).open(newline='') as f:
            yield from csv.DictReader(f,delimiter='\t')
    def cell(address):
        return cache.maps[0][0]+(struct.unpack('<Q',cache.read(address,8))[0]&0x3ffffffff)
    entry=report['sb_entry']['entry']
    w=struct.unpack('<56I',cache.read(entry,224))
    guard=cell(page(entry+48,w[12])+8*(w[13]>>10&4095))
    need(guard==export(cache,'/usr/lib/system/libsystem_c.dylib','___stack_chk_guard'),'Guard export')
    pc=entry+47*4
    need(w[47]&0x9f00001f==0x90000018 and w[48]&0xffc003ff==0xf9400300,'Class load')
    cls=cell(page(pc,w[47])+8*(w[48]>>10&4095))
    names=[r['Class'] for r in rows('class') if int(r['Class VA'],16)==cls]
    need(names==['SBDefaults'],'Initial class')
    selectors=[]
    targets=set()
    for i in (49,52,55):
        need(w[i]>>26==37,'Expected message call')
        stub=branch(entry+4*i,w[i])
        a,b,c=struct.unpack('<III',cache.read(stub,12))
        need(a&0x9f00001f==0x90000001 and b&0xffc003ff==0x91000021 and c>>26==5,'Selector stub')
        selectors.append(audit.string(cache.read(page(stub,a)+(b>>10&4095),128),0))
        targets.add(branch(stub+8,c))
    need(selectors==['localDefaults','miscellaneousDefaults','enableDynamicJetsamLimits']
         and len(targets)==1,'Unexpected message chain')
    methods=[r for r in rows('method') if r['Class']==names[0] and r['Kind']=='+' and
             r['Selector']==selectors[0] and r['List image']==report['roots'][0]]
    need(len(methods)==1 and methods[0]['Type encoding']=='@16@0:8','First class method')
    at=int(methods[0]['List VA'],16)+16+12*int(methods[0]['Entry'])
    local=at+struct.unpack('<i',cache.read(at,4))[0]
    log=report['sb_entry']['log']
    for function in (log,local):
        body=struct.unpack('<17I',cache.read(function,68))
        need(resolve(cache,function+36,body[9])==export(cache,OBJC,'_objc_retainAutoreleaseReturnValue'),
             'Unexpected singleton return')
        init=branch(function+52,body[13])
        stub=branch(init+16,audit.u32(cache.read(init+16,4),0))
        a,b,c,d=struct.unpack('<4I',cache.read(stub,16))
        need(a&0x9f00001f==0x90000011 and b&0xffc003ff==0x91000231 and
             (c,d)==(0xf9400230,0xd71f0a11),'Unexpected singleton binding')
        target=cell(page(stub,a)+(b>>10&4095))
        need(target==export(cache,'/usr/lib/system/libdispatch.dylib','_dispatch_once'),'Once export')
    return dict(evidence='static only',first_class=names[0],selectors=selectors,
                first_method=hex(local),shared_bindings=['_dispatch_once','_objc_retainAutoreleaseReturnValue'])
