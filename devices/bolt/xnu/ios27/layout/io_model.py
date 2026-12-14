"""SpringBoard's launch queue, once helper and process I/O policy in 24A446."""
import hashlib,json,struct
from inventory import audit
from frameworks import need
from entry_model import branch,page,resolve,export,OBJC,TRACE
from user_model import KERNEL

DISPATCH='/usr/lib/system/libdispatch.dylib'
SETUP='/System/Library/PrivateFrameworks/SetupAssistant.framework/SetupAssistant'
HOME='/System/Library/PrivateFrameworks/SpringBoardHome.framework/SpringBoardHome'
FORMAT='Error setting low space io policy: %d (%s)'
PINS={
    'main':(126,'24bc9c48c929940f8e345a535a086c2c62b0ca31acc29628a939dbb5dba1312f'),
    'get':(15,'c845111beb4f52d260082241e6196821eb62c1ad3f09df206951fac930d05d35'),
    'set':(36,'0d9968a9b0a3cc5b2c5e81a5d03c4879343c4ec4dbfd9f41149e932a14931600'),
    'cold':(3,'704cafe1010b3ea7defcd6d0904dd56a23d49fbfe40601632745958fedd1157b'),
    'err':(30,'1363060c96a90171c3fee2742d47048b559eca1820dfb3196eea97e143816c25'),
    'header':(3,'e7f2a98dda90d2ed62422b1f7c38f31429d031a127dbf03d2c4d4f413dfd25b4'),
    'invoke':(1,'0c086b5379f1beec6b1fe692086f9ceeefd20a6811aad5f10852e61ec6327ca6'),
    'sent':(11,'ed9bf5d37cc6f0f82dd10b7198697068410ba58fcb1ce3e654c2fbe0edccb02e'),
    'thunk':(1,'25c12808ae18cc388108cccffc0df03eb6ddac2b80ca4ce74b03416db789508c'),
    'once':(5,'3dc405706fece9f6144cf9bbc5f410c7a576d07ad20ff5353eb64cfabd8fb307'),
    'prepare':(4,'bb57a961291abe752437a85ed0c3ecd3d2b07bbd27688c1e8fc5b7cf70d04e24'),
}


def inspect(lab,report):
    folder=lab/'storage-lab/userspace'
    c=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    sb=report['roots'][0]
    ranges,b={},{}
    def u(a): return audit.u32(c.read(a,4),0)
    def q(a): return struct.unpack('<Q',c.read(a,8))[0]
    def ptr(a): return c.maps[0][0]+(q(a)&0x3ffffffff)
    def pair(a,scale=1): return page(a,u(a))+(u(a+4)>>10&4095)*scale
    def target(a): return branch(a,u(a))
    def source(key,a):
        n,digest=PINS[key]
        raw=c.read(a,4*n)
        need(hashlib.sha256(raw).hexdigest()==digest,'Changed I/O path '+key)
        b[key]=struct.unpack('<%dI'%n,raw)
        ranges[key]=[a,len(raw),audit.mix(audit.SEED,raw)]
        return a
    def call(pc,lib,sym):
        a=resolve(c,pc,u(pc))
        need(a==export(c,lib,sym),'I/O call '+sym)
        return a
    def indirect(pc,lib,sym):
        stub=target(pc)
        x,y,z,w=struct.unpack('<4I',c.read(stub,16))
        need(x&0x9f00001f==0x90000011 and y&0xffc003ff==0x91000231 and
             (z,w)==(0xf9400230,0xd71f0a11) and ptr(pair(stub))==export(c,lib,sym),
             'I/O import '+sym)
    def capture(a):
        need(u(a+8)==0x50000000 and not u(a+12) and q(ptr(a+24)+8)==32,'Global block')
        return ptr(a+16)

    main=source('main',report['sb_entry']['entry'])
    indirect(main+4*107,DISPATCH,'_dispatch_get_global_queue')
    indirect(main+4*112,DISPATCH,'_dispatch_async')
    for i in (108,120): call(main+4*i,OBJC,'_objc_claimAutoreleasedReturnValue')
    for i in (113,125): call(main+4*i,OBJC,'_objc_release_x19')
    outer=pair(main+4*110)
    invoke=source('invoke',capture(outer))
    sent=source('sent',call(invoke,sb,'_SBPrepareLaunchSentinelIfNecessary'))
    thunk=source('thunk',target(sent+32))
    once=source('once',target(thunk))
    indirect(once+16,DISPATCH,'_dispatch_once')
    inner=pair(once+8)
    need(pair(sent,8)==pair(once) and ptr(inner)==ptr(outer) and ptr(inner+24)==ptr(outer+24),
         'Launch once token and global block descriptors')
    prepare=source('prepare',capture(inner))
    call(prepare+12,SETUP,'_BYSetupAssistantPrepareLaunchSentinel')
    get=source('get',export(c,KERNEL,'_getiopolicy_np'))
    setter=source('set',call(main+4*117,KERNEL,'_setiopolicy_np'))
    for pc in (get+32,setter+32): call(pc,KERNEL,'___iopolicysys')
    need(u(main+4*118)==0x34000100 and u(main+4*124)==0x35008ae0,'Policy branches')
    call(main+4*119,HOME,'_SBLogCommon')
    call(main+4*123,TRACE,'_os_log_type_enabled')
    cold=source('cold',main+4*124+4444)
    need(target(cold+8)==main+4*125,'Error recovery')
    err=source('err',target(cold+4))
    for pc in (err+24,err+32): call(pc,KERNEL,'___error')
    indirect(err+40,'/usr/lib/system/libsystem_c.dylib','_strerror')
    header=source('header',target(err+72))
    need(pair(header)==c.images[sb] and q(pair(err+44,8))==0x4000202 and
         audit.string(c.read(pair(err+76),128),0)==FORMAT,'Low space error payload')
    call(err+100,TRACE,'__os_log_error_impl')
    return ranges,b


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['io'],'Changed I/O inputs')
    def frame(key,start=0):
        words=list(b[key])
        if arch=='baseline':
            need((words[start],words[-1])==(0xd503237f,0xd65f0fff),'I/O frame')
            words[start],words[-1]=0xd503201f,0xd65f03c0
        return words
    main,calls,refs=parts['_lab_sb_prefix']
    need(b['main'][:105]==main,'I/O boundary')
    calls.update({107:'_lab_global_queue',108:'_lab_queue_claim',112:'_lab_submit_launch',
                  113:'_lab_queue_release',117:'_setiopolicy_np',119:'_lab_io_common',
                  120:'_lab_io_claim',123:'_lab_io_enabled',124:'_lab_io_cold',125:'_lab_io_release'})
    refs[110]=('_lab_launch_block',1,None)
    parts['_lab_sb_prefix']=(b['main'],calls,refs)
    parts['_getiopolicy_np']=(frame('get'),{8:'_lab_iopolicysys'},{})
    parts['_setiopolicy_np']=(frame('set'),{8:'_lab_iopolicysys'},{11:('__libkernel_functions',8,8)})
    parts['_lab_io_cold']=(b['cold'],{1:'_lab_io_error',2:'_lab_io_resume'},{})
    parts['_lab_io_error']=(frame('err'),{6:'___error',8:'___error',10:'_strerror',
                             18:'_lab_io_header',25:'_lab_io_log'},
                            {11:('_lab_io_pair',8,'flags'),19:('_lab_io_format',3,None)})
    parts['_lab_io_header']=(b['header'],{},{0:('_lab_image_header',0,None)})
    parts['_lab_launch_invoke']=(b['invoke'],{0:'_SBPrepareLaunchSentinelIfNecessary'},{})
    parts['_SBPrepareLaunchSentinelIfNecessary']=(frame('sent',5),{8:'_lab_sentinel_thunk'},
                                                 {0:('_lab_sentinel_once',8,8)})
    parts['_lab_sentinel_thunk']=(b['thunk'],{0:'_lab_sentinel_slow'},{})
    parts['_lab_sentinel_slow']=(b['once'],{4:'_lab_launch_once'},
                                 {0:('_lab_sentinel_once',0,None),2:('_lab_once_block',1,None)})
    # End this four-word prologue/call with the matching two-word epilogue.
    prepare=list(b['prepare'])+frame('sent',5)[9:]
    prepare[0]=frame('sent',5)[5]
    parts['_lab_setup_entry']=(prepare,{3:'_lab_setup_boundary'},{})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in ranges.values())
    return '#define LAB_IO 1\nstatic const uint64_t io_ranges[][3]={\n'+rows+'};\n'


def lines():
    return ['LIBKERNEL SB IO 4 low-space requests, 4 denied, 4 error logs, 4 unchanged',
            'LIBKERNEL SB IO queue 25, 2 submissions, 2 worker calls, 1 setup boundary']


def verify_abi(lab,work):
    """Match the guest syscall and 12-byte policy record in both XNU trees."""
    import re
    for tree in (lab/'xnu-12377-hakios',work.parent/'xnu'):
        generated=tree/'BUILD/obj/DEVELOPMENT_ARM64_BCM2837/bsd/sys/syscall.h'
        public=(tree/'bsd/sys/resource.h').read_text()
        private=(tree/'bsd/sys/resource_private.h').read_text()
        for text,name,expected in [
                (generated.read_text(),'SYS_iopolicysys',322),
                (private,'IOPOL_CMD_GET',1),(private,'IOPOL_CMD_SET',2),
                (public,'IOPOL_SCOPE_PROCESS',0),
                (public,'IOPOL_TYPE_VFS_ALLOW_LOW_SPACE_WRITES',9),
                (public,'IOPOL_VFS_ALLOW_LOW_SPACE_WRITES_OFF',0),
                (public,'IOPOL_VFS_ALLOW_LOW_SPACE_WRITES_ON',1)]:
            match=re.search(r'(?m)^#define\s+'+name+r'\s+(0x[\da-fA-F]+|\d+)\b',text)
            need(match and int(match[1],0)==expected,'I/O ABI mismatch '+name)
        record=' '.join(re.sub(r'/\*.*?\*/','',private,flags=re.S).split())
        need('struct _iopol_param_t { int iop_scope; int iop_iotype; int iop_policy; };' in record,
             'I/O policy record mismatch')
    print('PASS both XNU I/O policy headers and syscall layouts')
