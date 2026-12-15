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
    versions=[]
    for _ in range(audit.u32(data,16)):
        cmd,size=struct.unpack_from('<II',data,off)
        if cmd==0x32: versions.append(struct.unpack_from('<3I',data,off+8))
        if cmd==0x80000028: entries.append(struct.unpack_from('<Q',data,off+8)[0])
        off+=size
    if 'uikit' in report:
        need(versions==[(2,27<<16,27<<16)],'Launcher iOS SDK')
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


# Some routines reuse one ADRP across multiple loads or stores.
# Each tuple identifies a word relative to that ADRP, its instruction and opcode.
SHARED_REFS={
    'trait_base':[(i,'ldr x0',0xf9400000) for i in (1,5)],
    'ma_sets':[(i,'ldr x0',0xf9400000) for i in (1,6,11)],
    'pf_defaults':[(i,'ldr x0',0xf9400000) for i in (1,5)],
    'pf_thermal':[(i,'ldr x0',0xf9400000) for i in (1,16)],
    'ap_colors':[(i,'ldr x0',0xf9400000) for i in (1,86)],
    'rs_flag':[(1,'ldrb w8',0x39400008)],
    'rs_signed24':[(1,'ldrsw x24',0xb9800018)],
    'rs_maps':[(i,'ldr x0',0xf9400000) for i in (1,7)],
    'rs_caches':[(i,'ldr x0',0xf9400000) for i in (1,6,11,16,21,26)],
    'hb_auth':[(i,'ldr x0',0xf9400000) for i in (1,10,19)],
    'hb_layout':[(i,'ldr x0',0xf9400000) for i in (1,7)],
    'hb_sets':[(i,'ldr x0',0xf9400000) for i in (1,8,11,143)],
    'dp_tables':[(i,'ldr x0',0xf9400000) for i in (1,8)],
    'dp_managers':[(i,'ldr x0',0xf9400000) for i in (1,13)],
    'st_resolvers':[(i,'ldr x0',0xf9400000) for i in (1,27)],
    'st_dicts':[(i,'ldr x0',0xf9400000) for i in (1,15)],
    'st_block_flags':[(126,'ldr d0',0xfd400000)],
    'st_double8':[(1,'ldr d8',0xfd400008)],
    **{f'st_signed{i}':[(1,f'ldrsw x{i}',0xb9800000|i)] for i in (20,21,23,27)},
    'ca_app_class':[(i,'ldr x0',0xf9400000) for i in (134,205)],
    'ca_app':[(1,'ldr x8',0xf9400008),(16,'ldr x2',0xf9400002),(45,'ldr x8',0xf9400008),(97,'ldr x0',0xf9400000)],
    'ca_keyboard_scene':[(i,'ldr x0',0xf9400000) for i in (1,3)],
    'ca_keyboard':[(i,'ldr x0',0xf9400000) for i in (1,9,12)],
    **{f'ca_offset{i}':[(1,f'ldrsw x{i}',0xb9800000|i)] for i in (20,25,26)},
    'ws_fence':[(134,'ldr x0',0xf9400000)],
    'ws_app':[(1,'ldr x8',0xf9400008),(16,'ldr x2',0xf9400002),(45,'ldr x8',0xf9400008)],
    'ws_once':[(1,'ldrb w9',0x39400009),(5,'strb w9',0x39000009)],
    'ws_owner':[(i,'ldr x0',0xf9400000) for i in (1,15,30)],
    'ws_offset':[(1,'ldrsw x21',0xb9800015)],
    'ev_modes':[(1,'ldr x0',0xf9400000),(7,'str x0',0xf9000000)],
    'ev_app':[(i,'ldr x8',0xf9400008) for i in (1,5,8,11)]+[(6,'str x0',0xf9000000)],
    'ev_hash':[(i,'ldr x0',0xf9400000) for i in (1,10)],
    'ev_access':[(2,'strb w21',0x39000015),(6,'strb wzr',0x3900001f)],
    'ev_observe':[(1,'strb w21',0x39000015)],
    'ev_launch':[(25,'ldrb w8',0x39400008),(38,'strb w8',0x39000008)],
    'ev_array':[(6,'ldr x0',0xf9400000),(11,'ldr x20',0xf9400014)],
    'ev_tx':[(1,'ldr x0',0xf9400000),(6,'ldr x22',0xf9400016),(78,'ldr x0',0xf9400000)],
    'ev_current':[(i,'ldr x0',0xf9400000) for i in (30,44,47,59)],
    'path_text':[(1,'ldr x19',0xf9400013),(28,'ldr x0',0xf9400000)],
    'search_flags':[(1,'ldrb w8',0x39400008)],
    'host_store':[(1,'strb w19',0x39000013)],
    'host_read':[(1,'ldrb w20',0x39400014)],
    'snapshot_flag':[(1,'strb w2',0x39000002)],
    'defaults_receivers':[(i,'ldr x0',0xf9400000) for i in (1,51,115)],
    'pt_receivers':[(i,'ldr x0',0xf9400000) for i in (1,8,15,33)],
    'factories':[(i,'ldr x0',0xf9400000) for i in (1,6)],
    'flags8':[(1,'ldr d8',0xfd400008)],
    'restore_locals':[(i,'ldr x0',0xf9400000) for i in (1,105,257)],
    'locals':[(i,'ldr x0',0xf9400000) for i in (1,105)],
    'builds':[(i,'ldr x0',0xf9400000) for i in (1,17)],
    'strings':[(i,'ldr x0',0xf9400000) for i in (1,15)],
    'charsets':[(i,'ldr x0',0xf9400000) for i in (1,48)],
    'center_flags':[(i,'ldrb w8',0x39400008) for i in (1,3,6)],
    'busy':[(1,'ldrb w8',0x39400008),(35,'strb w8',0x39000008)],
}


def assembly(values,parts=None):
    info,launcher,main,helper,header=values
    def emit(words,calls,data):
        lines=[f'.long {w:#x}' for w in words]
        for i,target in calls.items():
            if target=='_lab_io_cold':
                lines[i]='cbnz w0, '+target
            elif target=='_lab_io_release':
                lines[i]='.globl _lab_io_resume\n_lab_io_resume:\nbl '+target
            else:
                lines[i]=('bl ' if words[i]>>31 else 'b ')+target
        for i,(symbol,reg,load) in data.items():
            lines[i]=f'adrp x{reg}, {symbol}@PAGE'
            if load in SHARED_REFS:
                for delta,op,_ in SHARED_REFS[load]:
                    lines[i+delta]=f'{op}, [x{reg}, {symbol}@PAGEOFF]'
                continue
            if load=='init21':
                lines[i+1]=f'add x21, x{reg}, {symbol}@PAGEOFF'
                continue
            if load=='add26':
                lines[i+1]=f'add x26, x{reg}, {symbol}@PAGEOFF'
                continue
            if load=='add3':
                lines[i+1]=f'add x3, x{reg}, {symbol}@PAGEOFF'
                continue
            if load=='add1':
                lines[i+1]=f'add x1, x{reg}, {symbol}@PAGEOFF'
                continue
            if load=='store20':
                lines[i+1]=f'str x20, [x{reg}, {symbol}@PAGEOFF]'
                continue
            if load=='store_arg64':
                lines[i+1]=f'str x0, [x{reg}, {symbol}@PAGEOFF]'
                continue
            if load in ('read_byte','write_byte','mark_byte'):
                pos=i+2 if load=='mark_byte' else i+1
                op={'read_byte':'ldrb w0','write_byte':'strb w0','mark_byte':'strb w9'}[load]
                lines[pos]=f'{op}, [x{reg}, {symbol}@PAGEOFF]'
                continue
            if load in ('read_word','store_arg'):
                op='ldr w8' if load=='read_word' else 'str w0'
                lines[i+1]=f'{op}, [x{reg}, {symbol}@PAGEOFF]'
                continue
            if load=='offset':
                lines[i+1]=f'ldrsw x{reg}, [x{reg}, {symbol}@PAGEOFF]'
                continue
            if load=='flags':
                lines[i+1]=f'ldr d0, [x{reg}, {symbol}@PAGEOFF]'
                continue
            if load in ('replace','replace9'):
                dest=9 if load=='replace9' else 1
                lines[i+2]=f'str x0, [x{reg}, {symbol}@PAGEOFF]'
                load=dest
            lines[i+1]=(f'add x{reg}, x{reg}, {symbol}@PAGEOFF' if load is None else
                        f'ldr x{load}, [x{reg}, {symbol}@PAGEOFF]')
        return '\n'.join(lines)
    prefix=emit(main,CALLS,DATA)
    extra=checkpoint=''
    if parts:
        # Wallpaper's nil-terminated NSArray arguments use sp through sp+47.
        saved=48 if '_lab_wall_get' in parts else 40 if '_lab_image_get' in parts else 200
        prefix=emit(*parts['_lab_sb_prefix'])
        checkpoint='mov w4, w21\n'
        extra=''.join(f'.globl {key}\n{key}:\n{emit(*spec)}\n' for key,spec in parts.items()
                      if key!='_lab_sb_prefix')
        if '_proc_setthread_cpupercent' in parts:
            extra+='b _lab_ui_invalid\n'
        if '_lab_is_multi' in parts:
            for reg in (19,20):
                extra+=f'.globl _lab_mode_release{reg}\n_lab_mode_release{reg}:\nmov x0, x{reg}\nb _lab_mode_release\n'
        if '_lab_setup_entry' in parts:
            for kind in ('queue','io'):
                extra+=f'.globl _lab_{kind}_release\n_lab_{kind}_release:\nmov x0, x19\nb _lab_{kind}_drop\n'
        if '_lab_language_invoke' in parts:
            extra+='.globl _lab_release_x9\n_lab_release_x9:\nmov x0, x9\nb _objc_release\n'
            for flag,suffix in enumerate(('same','changed')):
                symbol='_lab_languages_'+suffix
                extra+=f'.globl {symbol}\n{symbol}:\nmov x0, x19\nmov w1, #{flag}\nb _lab_lang_decision\n'
        if '_lab_build_init' in parts:
            # Preserve the two earlier observations before x20 and x21 are reused.
            extra+=f'.globl _lab_version_local\n_lab_version_local:\nstp w21, w20, [sp, #{saved}]\nb _lab_send_local\n'
            extra+='.globl _lab_vhold2\n_lab_vhold2:\nmov x0, x2\nb _lab_vhold\n'
            for reg in (8,19,20,21,22,23,24,25):
                extra+=f'.globl _lab_vdrop{reg}\n_lab_vdrop{reg}:\nmov x0, x{reg}\nb _lab_vdrop\n'
        if '_lab_file_init' in parts:
            for action,regs in [('phold',(8,19)),('pdrop',(19,20,21,22,23)),('vhold',(19,))]:
                for reg in regs:
                    sym=f'_lab_{action}{reg}'
                    extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _lab_{action}\n'
        if '_lab_default_manager' in parts:
            for fn,reg in [('fm_hold',19),('vhold',8),('list_hold',8),('pdrop',25),
                           ('list_drop',23),('list_drop',19)]:
                sym=f'_lab_{fn}{reg}'
                extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _lab_{fn}\n'
        if '_lab_image_get' in parts:
            extra+='.globl _lab_image_drop19\n_lab_image_drop19:\nmov x0, x19\nb _lab_image_drop\n'
            extra+='.globl _lab_hold_nil19\n_lab_hold_nil19:\nmov x0, x19\nb _lab_hold_nil\n'
            extra+='.globl _lab_pdrop24\n_lab_pdrop24:\nmov x0, x24\nb _lab_pdrop\n'
            for fn,regs in [('mig_drop',(8,19,21,22,24,25,28)),('mig_hold',(8,20,22,25)),
                            ('name_drop',(19,)),('options_drop',(21,))]:
                for reg in regs:
                    sym=f'_lab_{fn}{reg}'
                    extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _lab_{fn}\n'
        if '_lab_wall_get' in parts:
            for fn,regs in [('wall_drop',(20,)),('wall_list_hold',(21,)),('wall_list_drop',(24,)),
                            ('pt_drop',(20,)),('pdrop',(26,)),('profile_drop',(19,)),('previous_drop',(9,)),
                            ('wall_options_drop',(19,)),('wall_queue_drop',(22,)),('group_hold',(21,)),
                            ('wall_ref',(8,22)),('wall_unref',(8,19,21,22))]:
                for reg in regs:
                    sym=f'_lab_{fn}{reg}'
                    extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _lab_{fn}\n'
        if '_lab_snap_delete' in parts:
            for fn,regs in [('sd_drop',(19,20,21,22)),('manager_drop',(8,21)),('list_drop_keys',(21,)),
                            ('wall_list_drop',(21,)),('pdrop',(8,27)),('list_drop',(8,)),('release_x',(27,28))]:
                for reg in regs:
                    sym=f'_lab_{fn}{reg}'
                    target='_objc_release' if fn=='release_x' else '_lab_'+fn
                    extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb {target}\n'
        if '_lab_ch_get' in parts:
            for fn,regs in [('ch_defer',(8,20,21,24,25)),('ch_drop',(8,19,20,21,22,23)),
                            ('ch_hold',(1,2,19,20)),('session_drop',(19,)),('session_options_drop',(21,)),
                            ('session_name_drop',(19,))]:
                for reg in regs:
                    sym=f'_lab_{fn}{reg}'
                    extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _lab_{fn}\n'
        extra+='.globl _lab_release_x1\n_lab_release_x1:\nmov x0, x1\nb _objc_release\n'
    landing=''
    if parts and '_lab_setup_entry' in parts:
        # Both paths meet here. Track the actual submission separately from w20.
        landing='adrp x8, _lab_submitted@PAGE\nldr w5, [x8, _lab_submitted@PAGEOFF]\nmov w6, w20\n'
        if '_lab_build_init' in parts:
            landing=landing.replace('mov w6, w20',f'ldr w6, [sp, #{saved+4}]')
            checkpoint=f'ldr w4, [sp, #{saved}]\nmov x7, sp\n'
            if '_lab_file_init' in parts and '_lab_default_manager' not in parts:
                checkpoint='str x21, [sp, #64]\n'+checkpoint
    elif parts and '_lab_is_multi' in parts:
        # CBZ at index 97 lands at 114. Stop the fallthrough after trace 104.
        landing="""mov w5, #1
b 1f
.space 28
mov w5, #0
1: mov w6, w20
"""
    exitcode=f"""{landing}ldr x0, [sp, #80]
ldr x1, [x29, #-120]
ldr w2, [sp, #92]
ldr x3, [sp, #96]
{checkpoint}bl _lab_pool_checkpoint
add sp, sp, #1632
ldp x29, x30, [sp, #96]
ldp x20, x19, [sp, #80]
ldp x22, x21, [sp, #64]
ldp x24, x23, [sp, #48]
ldp x26, x25, [sp, #32]
ldp x28, x27, [sp, #16]
ldp d9, d8, [sp], #112
autibsp
ret"""
    if parts and '_lab_uikit' in parts:
        # At word 1283 x0 already contains the pool. Preserve the link
        # register so the checkpoint returns to the shell options block.
        exitcode=f""".globl _lab_ui_pool
_lab_ui_pool:
{landing}ldr x1, [x29, #-120]
ldr w2, [sp, #92]
ldr x3, [sp, #96]
{checkpoint}b _lab_pool_checkpoint"""
        for fn,regs in [('fb_hold',[1]),('fb_end',[19,20,21]),('kit_hold',[2,8,19,22]),('kit_drop',[22])]:
            for reg in regs:
                sym=f'_lab_{fn}{reg}'
                extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _lab_{fn}\n'
    if parts and '_lab_ev_loop' in parts:
        for fn,reg in [('old',8),('old',9),('hold',8),('scene',8),('mux',21),('drop',22)]:
            sym=f'_lab_ev_{fn}{reg}'
            extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _lab_ev_{fn}_arg\n'
        for index in range(11):
            sym=f'_lab_ev_note{index}'
            extra+=f'.globl {sym}\n{sym}:\nmov w1, #{index}\nb _lab_ev_note\n'
    if parts and '_lab_ws_start' in parts:
        drops=(19,20,21,22,23,25,26)
        if '_lab_ca_space_init' in parts: drops+=(27,28)
        for fn,regs in [('arg',(2,3,4,19,20,21,22,23)),('drop',drops)]:
            for reg in regs:
                sym=f'_lab_ws_{fn}{reg}'
                end='ret' if fn=='drop' else f'mov x0, x{reg}\nret'
                extra+=f'.globl {sym}\n{sym}:\n{end}\n'
    if parts and '_lab_st_controller' in parts:
        for reg in (1,8):
            sym=f'_lab_st_x{reg}'
            extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nret\n'
    if parts and '_lab_hb_deliver' in parts:
        # The notification block clears the ivar and releases the prior set in x9.
        extra+='.globl _lab_hb_old9\n_lab_hb_old9:\nmov x0, x9\nb _lab_hb_clear\n'
    if parts and '_lab_rs_bind' in parts:
        for reg in (25,27):
            sym=f'_lab_rs_arg{reg}'
            extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nret\n'
    if parts and '_lab_ap_bind' in parts:
        for reg in (24,26):
            sym=f'_lab_ap_arg{reg}'
            extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nret\n'
    if parts and '_lab_pf_thermal' in parts:
        for reg in ((21,22,24,25) if '_lab_ma_items' in parts else (21,22)):
            sym=f'_lab_pf_drop{reg}'
            extra+=f'.globl {sym}\n{sym}:\nmov x0, x{reg}\nb _objc_release\n'
    # The stop label is also the end of the verified main instruction range.
    return f""".text
.p2align 2
.globl _lab_sb_start
_lab_sb_start:
.long {launcher:#x}
.globl _lab_sb_prefix
_lab_sb_prefix:
{prefix}
.globl _lab_sb_stop
_lab_sb_stop:
{exitcode}
.globl _lab_sb_log
_lab_sb_log:
{emit(helper,LOG_CALLS,LOG_DATA)}
{extra}.section __TEXT,__const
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



def verify_binary(lab,binary,values,parts=None):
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
         symbols['_lab_sb_prefix']+len(parts['_lab_sb_prefix'][0] if parts else main)*4==symbols['_lab_sb_stop'],'Prefix boundary')
    def check(name,words,calls,refs):
        a=symbols[name]
        raw=section(name,4*len(words))
        shared_words={i+d for i,(_,_,load) in refs.items() if load in SHARED_REFS
                    for d,_,_ in SHARED_REFS[load]}
        def validate(actual):
            for i,word in enumerate(actual):
                pc=a+i*4
                if calls.get(i)=='_lab_io_cold':
                    delta=(word>>5)&0x7ffff
                    need(word&0xff00001f==0x35000000 and pc+4*((delta^0x40000)-0x40000)==symbols[calls[i]],
                         'Policy error branch')
                elif i in calls:
                    need(word>>26==words[i]>>26 and branch(pc,word)==symbols[calls[i]],f'Call binding {name} word {i} to {calls[i]}')
                elif i in refs:
                    sym,reg,load=refs[i]
                    op=actual[i+1]
                    need((word&0x9f00001f)==(0x90000000|reg),'Page register')
                    if load in SHARED_REFS:
                        for delta,_,base in SHARED_REFS[load]:
                            op=actual[i+delta]
                            scale=8 if base&~31 in (0xf9400000,0xfd400000,0xf9000000) else 4 if base&~31==0xb9800000 else 1
                            need(op&~(4095<<10)==base|reg<<5 and
                                 page(pc,word)+(op>>10&4095)*scale==symbols[sym],'Shared data reference')
                        continue
                    if load in ('read_byte','write_byte','mark_byte'):
                        if load=='mark_byte':
                            need(op==words[i+1],'Ephemeral flag value')
                            op=actual[i+2]
                        base={'read_byte':0x39400000,'write_byte':0x39000000,'mark_byte':0x39000009}[load]|reg<<5
                    elif load=='read_word': base=0xb9400008|reg<<5
                    elif load=='store_arg': base=0xb9000000|reg<<5
                    elif load=='offset': base=0xb9800000|reg<<5|reg
                    elif load=='flags': base=0xfd400000|reg<<5
                    elif load=='store20': base=0xf9000014|reg<<5
                    elif load=='init21': base=0x91000015|reg<<5
                    elif load=='add26': base=0x9100001a|reg<<5
                    elif load=='add3': base=0x91000003|reg<<5
                    elif load=='add1': base=0x91000001|reg<<5
                    elif load=='store_arg64': base=0xf9000000|reg<<5
                    elif load in ('replace','replace9'):
                        base=0xf9400000|reg<<5|(9 if load=='replace9' else 1)
                        need(actual[i+2]==(0xf9000000|reg<<5|(op&0x3ffc00)),'Replacement store')
                    else: base=(0x91000000|reg<<5|reg) if load is None else (0xf9400000|reg<<5|load)
                    need(op&~(4095<<10)==base,'Data reference')
                    scale=1 if load in (None,'add1','add3','add26','init21','read_byte','write_byte','mark_byte') else 4 if load in ('offset','read_word','store_arg') else 8
                    need(page(pc,word)+(op>>10&4095)*scale==symbols[sym],'Data binding')
                elif i not in shared_words and (i-1 not in refs or refs[i-1][2] in SHARED_REFS) and not (i-2 in refs and refs[i-2][2] in ('replace','replace9','mark_byte')):
                    need(word==words[i],'Changed startup instruction')
        actual=list(struct.unpack('<%dI'%len(words),raw))
        validate(actual)
        for i in range(len(actual)):
            changed=actual.copy()
            changed[i]^=1
            try: validate(changed)
            except ValueError: continue
            raise AssertionError((name,i,'Altered instruction accepted'))
    if parts:
        for label,spec in parts.items(): check(label,*spec)
        if '_lab_ev_loop' in parts:
            need(section('_lab_ev_touch',6)==b'Touch\0','Event log literal')
        if '_lab_uikit' in parts:
            from uikit_model import LITERALS
            for name,value in LITERALS.items():
                need(section('_lab_kit_'+name,len(value)+1)==value.encode()+b'\0','UIKit literal '+value)
        if '_lab_ch_get' in parts:
            from chrono_model import QUEUE,POINT
            for sym,text in [('ch_label',QUEUE),('ch_start_label',QUEUE+'-init'),('point_name',POINT),
                             ('session_name','Session'),('prior_name','previousProcessState')]:
                need(section('_lab_'+sym,len(text)+1)==text.encode()+b'\0','Chrono literal '+text)
        if '_lab_snap_delete' in parts:
            from snapshot_model import KEYS
            for index,value in KEYS.items():
                need(section(f'_lab_key{index}',len(value)+1)==value.encode()+b'\0','Defaults key '+value)
        if '_lab_wall_get' in parts:
            from wallpaper_model import NAMES
            literals=[(f'wall_name{i}',name) for i,name in enumerate(NAMES)]
            for label,value in [*literals,('sb_folder','SpringBoard'),('pt_name','com.apple.PrototypeTools')]:
                need(section('_lab_'+label,len(value)+1)==value.encode()+b'\0','Wallpaper literal '+value)
        if '_lab_image_get' in parts:
            for label,value in [('cache_component','Caches'),('cache_extension','sharedimagecache'),
                                ('persistent_name','Persistent')]:
                need(section('_lab_'+label,len(value)+1)==value.encode()+b'\0','Migration literal '+value)
        if '_lab_language_invoke' in parts:
            from language_model import NAME
            need(section('_lab_lang_name',len(NAME)+1)==NAME.encode()+b'\0','Language notification literal')
        if '_sqlite3_config' in parts:
            from sqlite_model import LITERALS
            need(symbols['_lab_sql_cases']==symbols['_sqlite3_config']+313*4,'SQLite case table position')
            for suffix,value in LITERALS.items():
                need(section('_lab_sql_'+suffix,len(value)+1)==value.encode()+b'\0','SQLite literal '+suffix)
        if '_lab_is_multi' in parts:
            if '_lab_setup_entry' in parts:
                x,y,z=struct.unpack('<3I',section('_lab_sb_stop',12))
                need(x&0x9f00001f==0x90000008 and y&0xffc003ff==0xb9400105 and z==(0xb94037e6 if '_lab_wall_get' in parts else 0xb9402fe6 if '_lab_image_get' in parts else 0xb940cfe6 if '_lab_build_init' in parts else 0x2a1403e6) and
                     page(symbols['_lab_sb_stop'],x)+4*(y>>10&4095)==symbols['_lab_submitted'] and
                     symbols['_lab_io_resume']==symbols['_lab_sb_prefix']+125*4,'I/O landing')
                from io_model import FORMAT
                need(section('_lab_io_format',len(FORMAT)+1)==FORMAT.encode()+b'\0','Error format')
            else:
                landing=struct.unpack('<11I',section('_lab_sb_stop',44))
                need(landing==(0x52800025,0x14000009,*([0]*7),0x52800005,0x2a1403e6),'User branch landing')
            for sym,value in [('_lab_startup_name',b'SB_STARTUP'),('_lab_startup_format',b' enableTelemetry=YES '),
                              ('_lab_init_name',b'init')]:
                need(section(sym,len(value)+1)==value+b'\0','UserManagement literal '+sym)
        if '_proc_setthread_cpupercent' in parts:
            cpu='_proc_setthread_cpupercent'
            tail=audit.u32(section(cpu,36),32)
            need(tail>>26==5 and branch(symbols[cpu]+32,tail)==symbols['_lab_ui_invalid'],'Limit error branch')
    else: check('_lab_sb_prefix',main,CALLS,DATA)
    check('_lab_sb_log',helper,LOG_CALLS,LOG_DATA)


def verify_entry(lab,work,report):
    values=inputs(lab,work,report)
    need(values[0]==report['sb_entry'],'Entry manifest')
    import defaults_model
    mutations=0
    for arch in ('baseline','experimental'):
        parts=defaults_model.plan(lab,report,arch)
        mutations+=17+(sum(len(p[0]) for p in parts.values()) if parts else 47)
        build=work/arch/'build'
        need((build/'entry_path.s').read_text()==assembly(values,parts),'Generated startup source')
        verify_binary(lab,build/'dyld',values,parts)
    static=next_messages(lab,work,report)
    (work/'next-messages.json').write_text(json.dumps(static,indent=2)+'\n')
    print(f'PASS entry bindings and original instructions, {mutations} altered words rejected')


def next_messages(lab,work,report):
    """Resolve the first three sends and the next call after the defaults branch."""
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
    result=dict(evidence='static only',first_class=names[0],selectors=selectors,
                first_method=hex(local),shared_bindings=['_dispatch_once','_objc_retainAutoreleaseReturnValue'])
    if 'defaults' in report:
        module='/System/Library/PrivateFrameworks/BaseBoard.framework/BaseBoard'
        name='_BSSetMainThreadPriorityFixedForUI'
        arg,call=struct.unpack('<II',cache.read(entry+61*4,8))
        need(arg==0x52800020 and call>>26==37 and resolve(cache,entry+62*4,call)==export(cache,module,name),
             'Unexpected call after defaults')
        result.update(evidence='relocated defaults test with project providers',
                      transaction='local observer only',
                      next_call=dict(image=module,symbol=name,argument=1,executed=False))
    if 'priority' in report:
        call=audit.u32(cache.read(entry+63*4,4),0)
        need(call>>26==37 and resolve(cache,entry+63*4,call)==log,'Second signpost call')
        result['priority_call']=result.pop('next_call')
        result['priority_call'].update(executed=True,mode='relocated, guest XNU policies, local diagnostics')
        result['next_call']=dict(symbol='_SBLogTelemetrySignposts',executed=False)
    if 'users' in report:
        result['startup_log']=result.pop('next_call')
        result['startup_log'].update(executed=True,event='SB_STARTUP',sink='local')
        result['user_manager']=dict(selectors=['sharedManager','isMultiUser'],mode='controlled inputs',
                                    single_stop=114,multi_stop=105)
        call=audit.u32(cache.read(entry+117*4,4),0)
        need(call>>26==37 and resolve(cache,entry+117*4,call)==export(cache,'/usr/lib/system/libsystem_kernel.dylib','_setiopolicy_np'),'Single-user continuation')
        result['next_single_user_call']=dict(symbol='_setiopolicy_np',executed=False)
        queued=[]
        for index,symbol in [(107,'_dispatch_get_global_queue'),(112,'_dispatch_async')]:
            pc=entry+4*index
            op=audit.u32(cache.read(pc,4),0)
            stub=branch(pc,op)
            a,b,c,d=struct.unpack('<4I',cache.read(stub,16))
            need(op>>26==37 and a&0x9f00001f==0x90000011 and b&0xffc003ff==0x91000231 and
                 (c,d)==(0xf9400230,0xd71f0a11) and
                 cell(page(stub,a)+(b>>10&4095))==export(cache,'/usr/lib/system/libdispatch.dylib',symbol),
                 'Multi-user continuation '+symbol)
            queued.append(dict(symbol=symbol,executed=False))
        result['next_multi_user_calls']=queued
    if 'io' in report:
        result['user_manager'].update(single_stop=126,multi_stop=126)
        result['process_io']=result.pop('next_single_user_call')
        result['process_io'].update(executed=True,arguments=[9,0,1],scope='guest process')
        result['multi_user_calls']=result.pop('next_multi_user_calls')
        for item in result['multi_user_calls']: item.update(executed=True,provider='project queue bindings')
        result['setup_assistant']=dict(symbol='_BYSetupAssistantPrepareLaunchSentinel',executed=False)
        # Check argument setup separately from the branch destinations.
        words=struct.unpack('<7I',cache.read(entry+126*4,28))
        need((words[0],words[1],words[3],words[5])==(0xa9007fff,0x528001a0,0x52800140,0x52800020),
             'SQLite argument setup')
        support='/System/Library/PrivateFrameworks/AppSupport.framework/AppSupport'
        sequence=[]
        for index,image,symbol,args in [
                (128,'/usr/lib/libsqlite3.dylib','_sqlite3_config',[13,0,0]),
                (130,support,'_CPSqliteSetDefaultPageCacheSize',[10]),
                (132,support,'_CPSqliteSetDefaultSharedCacheModeEnabledState',[1])]:
            call=words[index-126]
            need(call>>26==37 and resolve(cache,entry+index*4,call)==export(cache,image,symbol),
                 'SQLite continuation '+symbol)
            sequence.append(dict(image=image,symbol=symbol,arguments=args,executed=False))
        result['next_call']=sequence[0]
        result['following_calls']=sequence[1:]
    if 'sqlite' in report:
        from sqlite_model import continuation
        continuation(cache,entry,result)
    if 'language' in report:
        from language_model import continuation
        continuation(cache,entry,result)
    if 'version' in report:
        from version_model import continuation
        continuation(cache,entry,result)
    if 'paths' in report:
        from path_model import continuation
        continuation(cache,entry,result)
    if 'restore' in report:
        from restore_model import continuation
        continuation(cache,entry,result)
    if 'migration' in report:
        from migration_model import continuation
        continuation(cache,entry,result)
    if 'wallpaper' in report:
        from wallpaper_model import continuation
        continuation(cache,entry,result)
    if 'snapshots' in report:
        from snapshot_model import continuation
        continuation(cache,entry,result)
    if 'chrono' in report:
        from chrono_model import continuation
        continuation(cache,entry,result)
    if 'uikit' in report:
        from uikit_model import continuation
        continuation(cache,entry,result)
    if 'events' in report:
        from event_model import continuation
        continuation(cache,entry,result)
    if 'workspace' in report:
        from workspace_model import continuation
        continuation(cache,entry,result)
    if 'composition' in report:
        from composition_model import continuation
        continuation(cache,entry,result)
    if 'scene_space' in report:
        result['application'].update(scene='UIWindowScene through word 145, coordinate space stored',
            scene_stop=dict(word=146,next_selector='setContextCreationPolicyHolder:',call_word=148,executed=False))
    if 'scene_holder' in report:
        result['application'].update(scene='UIWindowScene through word 148, weak binder holder stored',
            scene_stop=dict(word=149,next_selector='_allWindowsKeepContextInBackground',call_word=151,executed=False))
    if 'controller' in report:
        from controller_model import continuation
        continuation(cache,entry,result)
    if 'splash' in report:
        from splash_model import continuation
        continuation(cache,entry,result)
    if 'buttons' in report:
        from buttons_model import continuation
        continuation(cache,entry,result)
    if 'restart' in report:
        from restart_model import continuation
        continuation(cache,entry,result)
    if 'appearance' in report:
        from appearance_model import continuation
        continuation(cache,entry,result)
    if 'preferences' in report:
        from preferences_model import continuation
        continuation(cache,entry,result)
    if 'policy' in report:
        from policy_model import continuation
        continuation(cache,entry,result)
    if 'alerts' in report:
        from alerts_model import continuation
        continuation(cache,entry,result)
    if 'notification_center' in report:
        from notification_model import continuation
        continuation(cache,entry,result)
    return result
