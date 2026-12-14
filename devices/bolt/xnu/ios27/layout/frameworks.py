"""Independent 24A446 import inventory and local interpreter name comparison."""
from collections import Counter
import re
import struct
import subprocess
from inventory import audit

XPC='/usr/lib/system/libxpc.dylib'
CF='/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'
QUEUE_CALLS={'_dispatch_'+suffix for suffix in (
    'queue_create','queue_get_label','suspend','resume','retain','release','set_context',
    'get_context','activate','source_create','source_get_handle','source_set_event_handler',
    'source_set_event_handler_f','source_set_mandatory_cancel_handler',
    'source_set_mandatory_cancel_handler_f','source_cancel','source_set_timer')}
SCHEDULING_CALLS={'_dispatch_'+suffix for suffix in (
    'queue_attr_make_with_qos_class','queue_create_with_target$V2','set_target_queue',
    'sync','sync_f','time')}
DATA_CALLS={'_dispatch_data_'+suffix for suffix in (
    'apply','apply_f','create','create_alloc','create_concat','create_map',
    'create_with_transform','get_flattened_bytes_4libxpc','get_size','make_memory_entry')
    }|{'_dispatch_read'}
DATA_OBJECTS={'__dispatch_data_'+suffix for suffix in ('empty','format_type_none','format_type_base64')}
XPC_DATA_CALLS={'_xpc_'+suffix for suffix in (
    'retain','release','data_create','data_create_with_dispatch_data','data_get_length',
    'data_get_bytes_ptr','dictionary_create','dictionary_get_count','dictionary_get_value',
    'dictionary_set_value','dictionary_get_data','dictionary_set_data')}
XPC_VALUE_CALLS={'_xpc_'+suffix for suffix in (
    'string_create','string_get_length','string_get_string_ptr',
    'bool_create','bool_get_value','double_create','double_get_value',
    'int64_create','int64_get_value',
    'array_append_value','array_apply','array_create','array_create_empty','array_get_count',
    'array_get_string','array_get_value','array_set_uint64','array_set_value',
    'dictionary_apply','dictionary_get_array','dictionary_get_bool','dictionary_get_double',
    'dictionary_get_int64','dictionary_get_string','dictionary_get_uint64',
    'dictionary_set_bool','dictionary_set_int64','dictionary_set_string','dictionary_set_uint64',
    'connection_create_mach_service','connection_activate','connection_cancel',
    'connection_get_context','connection_get_pid','connection_set_context',
    'connection_set_event_handler','connection_set_finalizer_f','connection_send_barrier',
    'connection_send_message_with_reply','connection_send_message_with_reply_sync')}
XPC_ENDPOINT_CALLS={'_xpc_'+suffix for suffix in (
    'date_create','date_get_value','uuid_create','uuid_get_bytes','endpoint_create',
    'connection_create','connection_create_from_endpoint','connection_set_target_queue',
    'connection_send_message')}
XPC_OBJECT_CALLS={'_xpc_'+suffix for suffix in (
    'copy','equal','get_type','null_create','dictionary_create_reply','dictionary_get_remote_connection')}
XPC_OBJECT_TYPES={'__xpc_type_'+suffix for suffix in (
    'array','bool','connection','data','date','dictionary','double','int64','null','string','uuid')}
XPC_LOCAL_TYPES={'__xpc_type_uint64','__xpc_type_endpoint'}
XPC_TRANSFER_CALLS={'_xpc_dictionary_'+suffix for suffix in ('set_fd','dup_fd','handoff_reply')}
XPC_TRANSFER_GLOBALS={'__xpc_type_error','__xpc_error_connection_interrupted',
                      '__xpc_error_connection_invalid','__xpc_error_termination_imminent'}
BOOTSTRAP_CALLS={'_bootstrap_check_in','_bootstrap_register2','_bootstrap_look_up2',
                 '_bootstrap_strerror','_os_transaction_create','_xpc_copy_bootstrap'}
PLATFORM='/usr/lib/system/libsystem_platform.dylib'
STRING_SHARED={PLATFORM:{'_'+n for n in (
    'memchr','memcmp','memcpy','memmove','strchr','strcmp','strlcat','strlcpy','strlen','strncmp','strnlen')},
    '/usr/lib/system/libsystem_c.dylib':{'_'+n for n in (
        '__strlcpy_chk','strdup','strerror','strndup','strnstr','strrchr','strsep','strtol','strtoll')},
    '/usr/lib/system/libsystem_kernel.dylib':{'___error'}}
STRING_EXTRA={'CoreFoundation':{'_memset','_strncpy','_strstr'},'libxpc':{'_strcpy'}}
STRING_API=set().union(*STRING_SHARED.values(),*STRING_EXTRA.values())


KERNEL='/usr/lib/system/libsystem_kernel.dylib'
MALLOC='/usr/lib/system/libsystem_malloc.dylib'
SYSTEM_SHARED={
    PLATFORM:{'_os_unfair_'+suffix for suffix in (
        'lock_assert_owner','lock_lock','lock_lock_with_options','lock_unlock',
        'recursive_lock_lock_with_options','recursive_lock_unlock')},
    MALLOC:{'_free','_malloc_size','_malloc_type_calloc','_malloc_type_malloc','_malloc_type_realloc'},
    KERNEL:{'_access','_close','_fcntl','_fstat','_fstatat','_open','_read','_stat'}}
SYSTEM_EXTRA={'CoreFoundation':{
    PLATFORM:{'_os_unfair_lock_trylock','_os_unfair_lock_assert_not_owner'},
    MALLOC:{'_malloc','_realloc'},KERNEL:{'_openat'}},'libxpc':{}}
SYSTEM_API=set().union(*SYSTEM_SHARED.values(),*SYSTEM_EXTRA['CoreFoundation'].values())


OBJC='/usr/lib/libobjc.A.dylib'
MESSAGES='/usr/lib/objc/libobjcMsgSend.dylib'
OBJC_DATA={'_OBJC_CLASS_$_NSObject','_OBJC_METACLASS_$_NSObject','__objc_empty_cache'}
OBJC_SHARED={
    OBJC:OBJC_DATA|{'_'+name for name in (
        'class_createInstance','class_getName','object_getClass','objc_getClass','objc_lookUpClass',
        'objc_alloc','objc_alloc_init','objc_opt_class','objc_opt_isKindOfClass','objc_storeWeak',
        'objc_autoreleasePoolPush','objc_autoreleasePoolPop')},
    MESSAGES:{'_objc_msgSend','_objc_msgSendSuper2'}}
OBJC_EXTRA={'CoreFoundation':{OBJC:{'_'+name for name in (
    'class_getInstanceMethod','class_getInstanceSize','class_getMethodImplementation',
    'class_getSuperclass','class_isMetaClass','class_respondsToSelector','objc_autorelease',
    'objc_opt_new','objc_opt_respondsToSelector','objc_opt_self','object_getClassName',
    'object_getIndexedIvars','object_getMethodImplementation','sel_getName','sel_getUid',
    'sel_registerName')}},'libxpc':{}}
OBJC_API=set().union(*OBJC_SHARED.values(),*OBJC_EXTRA['CoreFoundation'].values())


TAG_DATA={'_objc_debug_tag60_permutations','_objc_debug_taggedpointer_mask',
          '_objc_debug_taggedpointer_obfuscator'}
TAG_API=TAG_DATA|{'__objc_registerTaggedPointerClass'}


def missing_tags(imports,symbols,refs,calls):
    return missing_api(imports,symbols,refs & (calls|TAG_DATA),TAG_API,
                       {OBJC:TAG_API},{'CoreFoundation':{},'libxpc':{}})


def missing_objc(imports,symbols,refs,calls):
    return missing_api(imports,symbols,refs & (calls|OBJC_DATA),OBJC_API,OBJC_SHARED,OBJC_EXTRA)


def missing_api(imports,symbols,calls,api,shared,extras):
    missing=api-(symbols & calls)
    for image,extra in extras.items():
        for provider,required in shared.items():
            expected=required | extra.get(provider,set())
            actual={row['symbol'] for row in imports[image]['imports']
                    if row['provider']==provider and not row['weak']}
            missing |= expected-actual
    return missing


def missing_strings(imports,symbols,calls):
    return missing_api(imports,symbols,calls,STRING_API,STRING_SHARED,
                       {image:{PLATFORM:names} for image,names in STRING_EXTRA.items()})


def missing_system(imports,symbols,calls):
    return missing_api(imports,symbols,calls,SYSTEM_API,SYSTEM_SHARED,SYSTEM_EXTRA)


QUEUE_TYPES={'__dispatch_source_type_mach_recv','__dispatch_source_type_timer'}
TARGETS={'libxpc':(XPC,20,328,2),'CoreFoundation':(CF,5,885,0)}
need=audit.need


def undefined(cache,path):
    base=cache.images[path]
    meta=cache.image(path)
    va,_,fo,size=meta['linkedit']
    header=cache.read(base,32)
    n,length=struct.unpack_from('<II',header,16)
    need(length<=1024*1024 and n<=length//8,'Header bounds')
    data=cache.read(base+32,length)
    commands={}
    pos=0
    for _ in range(n):
        cmd,width=struct.unpack('<II',audit.cut(data,pos,8))
        need(width>=8 and width%8==0 and width<=length-pos,'Command bounds')
        if cmd in (2,11):
            need(cmd not in commands and width==(24 if cmd==2 else 80),'Symbol commands')
            commands[cmd]=data[pos:pos+width]
        pos+=width
    need(pos==length and len(commands)==2,'Missing tables')
    off,total,strings,span=struct.unpack_from('<4I',commands[2],8)
    first,count=struct.unpack_from('<II',commands[11],24)
    need(fo<=off and off+16*total<=fo+size and fo<=strings and strings+span<=fo+size
         and first+count<=total and 0<count<=4096,'LINKEDIT bounds')
    data=cache.read(va+off-fo+16*first,count*16)
    deps=meta['dependencies']
    for index,kind,section,desc,value in struct.iter_unpack('<IBBHQ',data):
        ordinal=desc>>8
        need(kind==1 and not section and not value and desc&255 in (0,64)
             and 1<=ordinal<=len(deps) and 0<index<span,'Unexpected undefined entry')
        raw=cache.read(va+strings-fo+index,min(4096,span-index))
        need(raw.find(b'\0')>0,'Unterminated import')
        name=raw.split(b'\0',1)[0].decode()
        declared,mode=deps[ordinal-1]
        route=cache.route(declared,name,set())
        need(route is not None,'No 24A446 provider for '+name)
        yield dict(symbol=name,ordinal=ordinal,weak=bool(desc&64),dependency=declared,mode=mode,
                   hops=[list(hop) for hop in route],provider=route[-1][1] if route else declared)


def inventory(cache):
    result={}
    for key,(path,deps,count,weak) in TARGETS.items():
        rows=list(undefined(cache,path))
        need(len(cache.image(path)['dependencies'])==deps and len(rows)==count and
             sum(r['weak'] for r in rows)==weak,'Unexpected 24A446 inventory '+key)
        h=audit.SEED
        for r in rows:
            h=audit.mix(h,bytes([64 if r['weak'] else 0,r['ordinal']]))
            for text in (r['symbol'],r['dependency'],r['mode']):
                h=audit.mix(h,text.encode()+b'\0')
            for step,target in r['hops']:
                h=audit.mix(h,step.encode()+target.encode()+b'\0')
            h=audit.mix(h,b'\0')
        result[key]=dict(path=path,dependencies=deps,imports=rows,weak=weak,digest=h,
                         startup=audit.startup_probe(cache,[path]))
    need(sum(r['provider']==XPC for r in result['CoreFoundation']['imports'])==103,
         'CoreFoundation to XPC edges')
    return result


def missing_objects(strong,symbols,calls,transfer=False,registry=False):
    extra=set()
    if transfer:
        extra=XPC_TRANSFER_CALLS-(strong & symbols & calls)
        extra|=XPC_TRANSFER_GLOBALS-(strong & symbols)
        extra|={'__xpc_type_fd'}-symbols
    if registry: extra|=BOOTSTRAP_CALLS-(strong & symbols & calls)
    return ((XPC_OBJECT_CALLS-(strong & symbols & calls)) |
            (XPC_OBJECT_TYPES-(strong & symbols)) |
            (XPC_LOCAL_TYPES-symbols) | extra)


def compare(lab,work,report,matrix,*,check_objects=None):
    """Use each finished dyld binary. Never compile expected answers into it."""
    report['interpreter_names']={}
    for name in matrix:
        binary=work/name/'build/dyld'
        nm=subprocess.check_output([lab/'bin/llvm-nm','-g','--defined-only',binary],text=True)
        symbols={line.split()[-1] for line in nm.splitlines() if line.strip()}
        need(symbols and '_dispatch_once' in symbols,'No interpreter symbols')
        if report.get('channel'):
            api={row['symbol'] for row in report['frameworks']['libxpc']['imports']
                 if row['symbol'].startswith('_dispatch_mach_') and not row['weak']}
            need(len(api)==16 and api<=symbols,'Missing Mach channel definition '+name)
            disasm=subprocess.check_output([lab/'bin/llvm-objdump','-d','--no-show-raw-insn',binary],
                                          text=True)
            calls=set(re.findall(r'\s(?:bl|b)\s+[^\n<]*<(_(?:dispatch|xpc|bootstrap|os_transaction)_[\w$]+)>',disasm))
            if report.get('strings'):
                branches=set(re.findall(r'\s(?:bl|b)\s+[^\n<]*<(_[\w$]+)>',disasm))
                missing=missing_strings(report['frameworks'],symbols,branches)
                need(not missing,('Missing string imports, definitions or calls',name,sorted(missing)))
                if check_objects:
                    from framework_controls import check_string_symbols
                    check_string_symbols(name,report['frameworks'],symbols,branches)
                if report.get('syscalls'):
                    # A preexisting call in an unrelated fixture cannot stand in
                    # for a reference from the guest system checks themselves.
                    refs=subprocess.check_output([lab/'bin/llvm-nm','-u',binary.parent/'system_lab.o'],
                                                 text=True)
                    exercised=branches & {line.split()[-1] for line in refs.splitlines() if line.strip()}
                    missing=missing_system(report['frameworks'],symbols,exercised)
                    need(not missing,('Missing system imports, definitions or calls',name,sorted(missing)))
                    if check_objects:
                        from framework_controls import check_system_symbols
                        check_system_symbols(name,report['frameworks'],symbols,exercised)
                if report.get('objc_runtime'):
                    refs=set(subprocess.check_output([lab/'bin/llvm-nm','-u',binary.parent/'objc_lab.o'],
                                                     text=True).split())
                    missing=missing_objc(report['frameworks'],symbols,refs,branches)
                    need(not missing,('Missing Objective-C runtime coverage',name,sorted(missing)))
                    if check_objects:
                        from framework_controls import check_objc_symbols
                        check_objc_symbols(name,report['frameworks'],symbols,refs,branches)
                if report.get('tagged'):
                    refs=set(subprocess.check_output([lab/'bin/llvm-nm','-u',binary.parent/'tagged_lab.o'],
                                                     text=True).split())
                    missing=missing_tags(report['frameworks'],symbols,refs,branches)
                    need(not missing,('Missing tagged coverage',name,sorted(missing)))
                    if check_objects:
                        from framework_controls import check_tag_symbols
                        check_tag_symbols(name,report['frameworks'],symbols,refs,branches)
            need(api<=calls,('Missing Mach call sites',name,sorted(api-calls)))
            if report.get('queues'):
                strong={r['symbol'] for r in report['frameworks']['libxpc']['imports']
                        if not r['weak'] and r['provider']=='/usr/lib/system/libdispatch.dylib'}
                need(QUEUE_CALLS|QUEUE_TYPES<=strong & symbols,'Missing queue/source symbols '+name)
                need(QUEUE_CALLS<=calls,('Missing queue call sites',name,sorted(QUEUE_CALLS-calls)))
                if report.get('scheduling'):
                    missing=SCHEDULING_CALLS-(strong & symbols & calls)
                    need(not missing,('Missing scheduling imports, definitions or calls',name,sorted(missing)))
                if report.get('buffers'):
                    missing=DATA_CALLS-(strong & symbols & calls)
                    missing|=DATA_OBJECTS-(strong & symbols)
                    need(not missing,('Missing data imports, definitions or calls',name,sorted(missing)))
            if report.get('xpc_data'):
                cf={r['symbol'] for r in report['frameworks']['CoreFoundation']['imports']
                    if not r['weak'] and r['provider']==XPC}
                missing=XPC_DATA_CALLS-(cf & symbols & calls)
                need(not missing,('Missing XPC data imports, definitions or calls',name,sorted(missing)))
                if report.get('values'):
                    # These two scalar helpers are local. CF imports the unsigned
                    # dictionary and array operations directly in this build.
                    local={'_xpc_uint64_create','_xpc_uint64_get_value'}
                    missing=XPC_VALUE_CALLS-(cf & symbols & calls)
                    missing|=local-(symbols & calls)
                    need(not missing,('Missing XPC value imports, definitions or calls',name,sorted(missing)))
                if report.get('endpoints'):
                    missing=XPC_ENDPOINT_CALLS-(cf & symbols & calls)
                    need(not missing,('Missing XPC endpoint imports, definitions or calls',name,sorted(missing)))
                if report.get('objects'):
                    transfer=report.get('transfer',False)
                    registry=report.get("registry",False)
                    missing=missing_objects(cf,symbols,calls,transfer,registry)
                    need(not missing,('Missing XPC object imports, definitions or calls',name,sorted(missing)))
                    if check_objects:
                        check_objects(name,cf,symbols,calls,transfer,registry)
        detail=report['interpreter_names'][name]={}
        for key,image in report['frameworks'].items():
            matches=[]
            providers={}
            h=audit.SEED
            for row in image['imports']:
                symbol=row['symbol']
                stats=providers.setdefault(row['provider'],Counter())
                stats['total']+=1
                if symbol in symbols:
                    matches.append(symbol)
                    stats['same_name']+=1
                    h=audit.mix(h,symbol.encode()+b'\0')
                else:
                    stats['missing_weak' if row['weak'] else 'missing_strong']+=1
            detail[key]=dict(matches=matches,digest=h,providers=providers)


def transcript(report,name):
    if 'frameworks' not in report: return []
    lines=[]
    for key,image in report['frameworks'].items():
        meta=image['startup']
        local=report['interpreter_names'][name][key]
        lines.extend([
            f'LIBKERNEL {key} deps {image["dependencies"]} imports {len(image["imports"])} weak {image["weak"]} routes {image["digest"]}',
            f'LIBKERNEL {key} offsets {meta["offsets"]} classes {meta["classes"]} categories {meta["categories"]} digest {meta["digest"]}',
            f'LIBKERNEL {key} interpreter names {len(local["matches"])} digest {local["digest"]}'])
    return lines


def write_comparison(lab,work,report,matrix,payload):
    """After verification, show fixture-only names separately from the guest measurement."""
    import csv
    fixtures={}
    for case in matrix:
        app,libraries,_=payload(case)
        owners={}
        for file in [app,*libraries.values()]:
            binary=work/case/'build'/file
            nm=subprocess.check_output([lab/'bin/llvm-nm','-g','--defined-only',binary],text=True)
            for line in nm.splitlines():
                if line.strip():
                    owners.setdefault(line.split()[-1],[]).append(file)
        fixtures[case]=owners
    with (work/'imports.tsv').open('w',newline='') as out:
        table=csv.writer(out,delimiter='\t',lineterminator='\n')
        table.writerow(['image','symbol','strength','ordinal','mode','declared','hops','provider',
                        *(f'{case} name found in' for case in matrix)])
        for key,item in report['frameworks'].items():
            names={case:set(report['interpreter_names'][case][key]['matches']) for case in matrix}
            for row in item['imports']:
                symbol=row['symbol']
                owners=[]
                for case in matrix:
                    found=['dyld'] if symbol in names[case] else []
                    found+=fixtures[case].get(symbol,[])
                    owners.append(','.join(found) or 'absent')
                table.writerow([key,symbol,'weak' if row['weak'] else 'strong',row['ordinal'],
                                row['mode'],row['dependency'],''.join(x[0] for x in row['hops']),
                                row['provider'],*owners])
