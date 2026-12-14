"""Resolve the UI priority path from private build 24A446 inputs."""
import hashlib,json,struct
from inventory import audit
from frameworks import need
from entry_model import export,resolve,page

BASE='/System/Library/PrivateFrameworks/BaseBoard.framework/BaseBoard'
PTHREAD='/usr/lib/system/libsystem_pthread.dylib'
KERNEL='/usr/lib/system/libsystem_kernel.dylib'
TRACE='/usr/lib/system/libsystem_trace.dylib'
SYMBOL='_BSSetMainThreadPriorityFixedForUI'
PINS={
    'main':(63,'9979c332c19926f67390ccbd9bf234b42f45987890f5dc60aeeec81a62556a3a'),
    'base':(109,'44c0276c3b33e7a843c02c95347ff42ae7fe1e7e9e263b32057dc415f64a307d'),
    'fixed':(4,'bad6c32b1911debe24c5147ae406aa13c73c11632ab10b6be400e6c8350c4a37'),
    'share':(4,'88addb3b8e8eba477c8b47eb8016254bfb3f8b721eb8bebf218a20f55d7e6a0e'),
    'cpu':(8,'59d25787795e9e046762f45fbfa83c26912a9b0b0632ff08d019a92ed5a0ff76'),
}


def inspect(lab,report):
    folder=lab/'storage-lab/userspace'
    cache=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    ranges,bodies={},{}
    def source(label,addr):
        count,digest=PINS[label]
        raw=cache.read(addr,count*4)
        need(hashlib.sha256(raw).hexdigest()==digest,'Changed priority code '+label)
        ranges[label]=[addr,len(raw),audit.mix(audit.SEED,raw)]
        bodies[label]=struct.unpack('<%dI'%count,raw)
        return addr
    def binding(label,i,lib,name):
        pc=ranges[label][0]+4*i
        addr=resolve(cache,pc,bodies[label][i])
        need(addr==export(cache,lib,name),'Priority binding '+name)
        return addr

    source('main',report['sb_entry']['entry'])
    base=source('base',binding('main',62,BASE,SYMBOL))
    binding('base',6,PTHREAD,'_pthread_main_np')
    source('fixed',binding('base',9,PTHREAD,'_pthread_set_fixedpriority_self'))
    source('share',binding('base',64,PTHREAD,'_pthread_set_timeshare_self'))
    for label in ('fixed','share'):
        binding(label,3,PTHREAD,'__pthread_set_properties_self')
    source('cpu',binding('base',18,KERNEL,'_proc_setthread_cpupercent'))
    binding('cpu',7,KERNEL,'_proc_rlimit_control')
    binding('base',25,KERNEL,'___error')
    for i in (14,23,49,69): binding('base',i,TRACE,'_os_log_type_enabled')
    for i in (90,107): binding('base',i,TRACE,'__os_log_error_impl')
    def ref(i,scale):
        words=bodies['base']
        return page(base+i*4,words[i])+(words[i+1]>>10&4095)*scale
    need(len({ref(i,8) for i in (11,20,38,46,59,66,83,100)})==1,'Logger cell')
    for i in (36,57,81,98): need(ref(i,1)==cache.images[BASE],'BaseBoard header')
    for i in (27,51,75,92):
        need(audit.u32(cache.read(ref(i,8),4),0)==(0x8200202 if i==27 else 0x8200102),'Log descriptor')
    for i in (30,54,78,95):
        need(audit.string(cache.read(ref(i,1),96),0)=='void BSSetMainThreadPriorityFixedForUI(BOOL)',
             'Priority function name')
    for i,tag in [(40,'proc_setthread_cpupercent'),(61,'Non-main thread'),
                  (85,'pthread_set_fixedpriority_self'),(102,'pthread_set_timeshare_self')]:
        need(tag in audit.string(cache.read(ref(i,1),128),0),'Priority error path')
    return ranges,bodies


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['priority'],'Changed priority inputs')
    main,calls,refs=parts['_lab_sb_prefix']
    need(b['main'][:61]==main,'Priority boundary')
    parts['_lab_sb_prefix']=(b['main'],{**calls,62:SYMBOL},refs)
    # Baseline CPUs lack RETAB. Use a matched unsigned entry/return pair.
    words=list(b['base'])
    if arch=='baseline':
        need((words[0],words[74])==(0xd503237f,0xd65f0fff),'Priority frame')
        words[0],words[74]=0xd503201f,0xd65f03c0
    calls={6:'_lab_ui_main',9:'_pthread_set_fixedpriority_self',18:'_proc_setthread_cpupercent',
           25:'___error',64:'_pthread_set_timeshare_self',90:'_lab_ui_log',107:'_lab_ui_log'}
    calls.update(dict.fromkeys((14,23,49,69),'_lab_ui_enabled'))
    refs={i:('_lab_ui_logger',0,0) for i in (11,20,46,66)}
    for i,reg,kind in [(27,9,'cpu'),(51,8,'worker'),(75,8,'fixed'),(92,8,'share')]:
        refs[i]=('_lab_ui_pair' if i==27 else '_lab_ui_single',reg,'flags')
        refs[i+3]=('_lab_ui_name',reg,None)
        # The longer CPU diagnostic includes the errno argument.
        j=i+(9 if i==27 else 6)
        refs[j]=('_lab_ui_header',0,None)
        refs[j+2]=('_lab_ui_logger',1,1)
        refs[j+4]=('_lab_ui_'+kind,3,None)
    parts[SYMBOL]=(words,calls,refs)
    for key,method in [('fixed','fixedpriority'),('share','timeshare')]:
        parts['_pthread_set_'+method+'_self']=(b[key],{3:'_lab_ui_properties'}, {})
    # Keep this last. Its two invalid-input branches land on the error shim.
    parts['_proc_setthread_cpupercent']=(b['cpu'],{7:'_lab_ui_limit'}, {})


def header(ranges):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in ranges.values())
    return '#define LAB_PRIORITY 1\nstatic const uint64_t priority_ranges[][3]={\n'+rows+'};\n'


def lines():
    return ['LIBKERNEL SB priority 4 fixed, 4 CPU limits 90 percent 30 ms, 4 restored',
            'LIBKERNEL SB priority XNU timeshare 1 fixed 0 restored 1, 4 cycles',
            'LIBKERNEL SB priority worker refused, 3 error paths, 2 invalid CPU arguments rejected']


def verify_abi(lab,work):
    """Cross-check the wire constants against the local XNU build headers."""
    import re
    for tree in (lab/'xnu-12377-hakios',work.parent/'xnu'):
        generated=tree/'BUILD/obj/DEVELOPMENT_ARM64_BCM2837'
        def constant(path,name,expected):
            match=re.search(r'(?m)^\s*(?:#define\s+)?'+name+r'\s+(?:=\s+)?(0x[\da-fA-F]+|\d+)\b',
                            path.read_text())
            need(match and int(match[1],0)==expected,'Priority ABI mismatch '+name)
        for name,n in [('SYS_bsdthread_ctl',478),('SYS_proc_rlimit_control',446)]:
            constant(generated/'bsd/sys/syscall.h',name,n)
        constant(tree/'bsd/sys/resource.h','RLIMIT_THREAD_CPULIMITS',3)
        constant(tree/'bsd/pthread/bsdthread_private.h','BSDTHREAD_CTL_SET_SELF',256)
        for kind,n in [('FIXEDPRIORITY',4),('TIMESHARE',8)]:
            constant(tree/'bsd/pthread/workqueue_internal.h','WORKQ_SET_SELF_'+kind+'_FLAG',n)
        constant(tree/'osfmk/mach/thread_policy.h','THREAD_EXTENDED_POLICY',1)
        mig=' '.join((generated/'osfmk/mach/thread_act.h').read_text().split())
        need('"thread_policy_get", 3618' in mig and
             'thread_policy_flavor_t flavor; mach_msg_type_number_t policy_infoCnt; boolean_t get_default; } __Request__thread_policy_get_t' in mig and
             'kern_return_t RetCode; mach_msg_type_number_t policy_infoCnt; integer_t policy_info[16]; boolean_t get_default; } __Reply__thread_policy_get_t' in mig,
             'Thread policy RPC mismatch')
    print('PASS both local XNU header sets, priority flags, syscalls and thread_policy_get layout')
