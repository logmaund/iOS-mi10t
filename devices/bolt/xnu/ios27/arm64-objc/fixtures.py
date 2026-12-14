"""Build and verify the project's fixed ARM64 class libraries and test interpreter."""
from pathlib import Path
import re, struct, subprocess, zlib

here=Path(__file__).resolve().parent
dyn=here.parent/'dynprobe'
usb=here.parents[1]/'usb-log'
LIB='/usr/lib/libClasses.dylib'
RETAIN=(19,20,21,23,25)
RELEASE=(8,19,20,21,22,23,24,25)
HELPERS=tuple(f'_objc_retain_x{r}' for r in RETAIN)+tuple(f'_objc_release_x{r}' for r in RELEASE)
IMPORTS=('_objc_msgSend','__objc_empty_cache','_class_createInstance','_objc_opt_class',
         '_objc_opt_self','_object_getClass','_class_getSuperclass','_OBJC_METACLASS_$_NSObject',
         '_class_isMetaClass','_class_getName','_objc_getClass','_objc_release',
         '_objc_retain','_objc_msgSendSuper2',*reversed(HELPERS),'_run_probe',
         '_OBJC_CLASS_$_BoltRoot','_OBJC_CLASS_$_BoltChild','_OBJC_CLASS_$_NSObject')
SELECTORS={b'probe:',b'bias:',b'class',b'self',b'isKindOfClass:'}
BUILDS={'base':(2,0,0),'changed':(4,0,0),'held':(2,3,0),'early':(2,4,0),'badload':(2,0,1)}

def need(ok,message):
    if not ok: raise ValueError(message)


def check_helper_code(data,symbols):
    # Verify the linked ARM64 code against the register in each symbol's
    # name independently of registers.def, which also generates the caller.
    for name in HELPERS:
        operation,register=name.rsplit('_x',1)
        pos=symbols[name]
        need(16384<=pos<=32768-8 and not pos%4,'Helper address '+name)
        move,branch=struct.unpack_from('<II',data,pos)
        # MOV x0,xN (ORR x0,xzr,xN), then an unconditional tail branch.
        need(move==(0xaa0003e0 | (int(register)<<16)),'Object register '+name)
        distance=symbols[operation]-(pos+4)
        need(distance%4==0 and branch==(0x14000000 | ((distance//4)&0x3ffffff)),
             'Ownership target '+name)


def inspect(path,tools):
    data=path.read_bytes()
    magic,cpu,sub,kind,count,size=struct.unpack_from('<6I',data)
    need((magic,cpu,sub,kind)==(0xfeedfacf,0x100000c,0,6) and 65536<len(data)<=81920,'ARM64 library')
    pos=32
    info=None
    names=[]
    segments=[]
    sections={}
    for _ in range(count):
        cmd,length=struct.unpack_from('<II',data,pos)
        need(8<=length<=32+size-pos and not length%8,'Command size')
        if cmd==25:
            name=data[pos+8:pos+24].rstrip(b'\0')
            vm,span,off,n,maximum,prot,nsects=struct.unpack_from('<4Q3I',data,pos+24)
            need(vm==off and span==n and maximum==prot and length==72+80*nsects,'Segment layout')
            segments.append((name,vm,n,prot))
            for j in range(nsects):
                row=pos+72+j*80
                key=data[row:row+16].rstrip(b'\0')
                address,extent=struct.unpack_from('<QQ',data,row+32)
                need(key not in sections and vm<=address<=address+extent<=vm+n,'Section range')
                sections[key]=(address,extent)
        elif cmd==13:
            names.append(data[pos+24:pos+length].rstrip(b'\0'))
        elif cmd==0x80000022:
            need(info is None and length==48,'Classic link info')
            info=pos
            rb,n,*binds,export,amount=struct.unpack_from('<10I',data,pos+8)
            need(rb==65536 and n>0 and not any(binds) and export==rb+n and
                 0<amount<=len(data)-export,'Unexpected imports or exports')
        need(cmd not in (12,0x80000034),'Unexpected dependency or pointer format')
        pos+=length
    need(pos==32+size and names==[LIB.encode()] and info is not None,'Library identity')
    need(segments==[(b'__TEXT',0,32768,5),(b'__DATA_CONST',32768,16384,3),
                    (b'__DATA',49152,16384,3),(b'__LINKEDIT',65536,len(data)-65536,1)],'Segments')
    need(sections[b'__objc_classlist']==(32768,24) and sections[b'__objc_nlclslist']==(32792,24)
         and sections[b'__mod_init_func']==(32816,8) and sections[b'__objc_data']==(49152,240),
         'Expected three classes and a single initializer')
    listing=subprocess.check_output(['/usr/bin/dyld_info','-fixups','-objc','-inits','-exports',path],text=True)
    rows=re.findall(r'(0x\w+)\s+rebase\s+(0x\w+)',listing)
    records={int(k,16):int(v,16) for k,v in rows}
    other=subprocess.check_output([tools/'llvm-objdump','--macho','--rebase',path],text=True)
    sites=tuple(int(s,16) for s in re.findall(r'(0x\w+)\s+pointer',other))
    need(len(rows)==len(records)==67 and sites==tuple(sorted(records)),'LLVM and dyld rebase agreement')
    for site,target in records.items():
        need(32768<=site<65536 and site%8==0 and 16384<=target<65536 and
             struct.unpack_from('<Q',data,site)[0]==target,'Metadata pointer')
    base,root,child=classes=tuple(records[32768+i*8] for i in range(3))
    need(classes==(49152,49232,49312)==tuple(records[32792+i*8] for i in range(3)),
         'Class and non-lazy class lists')
    meta=records[base]
    need(records[root+8]==base and records[child+8]==root and records[meta+8]==base and
         records[records[root]+8]==meta and records[records[child]+8]==records[root] and
         all(records[records[cls]]==meta for cls in classes),'Class and metaclass ancestry')
    start,n=sections[b'__text']
    need(start==16384 and start+n<=32768 and start<=records[32816]<start+n,'Code bounds')
    need(re.search(fr'0x{records[32816]:08X}\s+_class_init',listing) and
         re.search(r'0x[0-9A-Fa-f]+\s+_run_probe',listing),'Constructor and export')
    for method in ('+[NSObject load]','+[NSObject class]','-[NSObject class]','+[NSObject self]',
                   '-[NSObject self]','-[NSObject isKindOfClass:]','-[NSObject dealloc]','+[BoltRoot load]','+[BoltChild load]','-[BoltRoot dealloc]',
                   '-[BoltRoot probe:]','-[BoltChild probe:]','-[BoltRoot bias:]'):
        need(method in listing,method)
    need(sections[b'__objc_selrefs']==(0xc310,96) and
         all(off in records for off in range(0xc310,0xc370,8)), 'Library selector table')
    symbols=exports(path)
    need(set(symbols)==set(IMPORTS),'Exports')
    check_helper_code(data,symbols)
    return info,sites


def exports(path):
    listing=subprocess.check_output(['/usr/bin/dyld_info','-exports',path],text=True)
    return {name:int(off,16) for off,name in re.findall(r'(0x\w+)\s+(_\S+)',listing)}


def inspect_client(path,tools,*,service=False,mach=False):
    listing=subprocess.check_output(['/usr/bin/dyld_info','-segments','-fixups',path],text=True)
    fixes=re.findall(r'__DATA\s+(\w+)\s+(0x\w+)\s+(bind|rebase)\s+(\S+)',listing)
    need([row[0] for row in fixes]==['__got']*27+['__data']+['__objc_classrefs']*3+['__objc_selrefs']*5
         and [int(row[1],16) for row in fixes]==list(range(0x100008000,0x100008120,8)),
         '36 adjacent application fixups')
    need([row[2:] for row in fixes[:len(IMPORTS)]]==[('bind','libClasses/'+name) for name in IMPORTS],
         'Expected runtime functions, classes and root metaclass')
    data=path.read_bytes()
    names=[]
    for _,_,kind,target in fixes[len(IMPORTS):]:
        off=int(target,16)-0x100000000
        need(kind=='rebase' and 16384<=off<32768,'Application selector')
        names.append(data[off:data.index(b'\0',off,32768)])
    need(set(names)==SELECTORS,'Application selector names')
    stub=re.search(r'(0x\w+)\s+__stubs\s+288\b',listing)
    code=subprocess.check_output([tools/'llvm-objdump','--macho','-d',path],text=True)
    need(stub and len(re.findall(r'\bbl\s+'+stub[1].lower()+r'\b',code))==(29 if mach else 30 if service else 28),'Compiler message sends')
    calls=re.findall(r'\bbl\s+0x\w+\s+; symbol stub for: (_objc_(?:retain|release)_x\d+)',code)
    need(tuple(calls)==HELPERS,'Expected one call through every helper stub in order')
    headers=subprocess.check_output([tools/'llvm-objdump','--macho','--private-headers',path],text=True)
    chain=re.findall(r'cmd LC_DYLD_CHAINED_FIXUPS\s+cmdsize 16\s+dataoff 49152\s+datasize (\d+)',headers)
    need(len(chain)==1,'Chained application imports')
    return int(chain[0]),names


def build(lab,out,*,service=False,mach=False,xpc=False,layout=False,startup_libs=()):
    need(sum((service,mach,xpc))<=1,"Choose one service transport")
    out.mkdir(parents=True,exist_ok=True)
    tools=lab/'bin'
    def call(*args): subprocess.run(args,cwd=out,check=True)
    def cc(unit,obj,*opts):
        call(tools/'clang','-target','arm64-apple-ios16.5','-O2','-ffreestanding','-fno-stack-protector',
             '-fno-builtin','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',*opts,'-c',unit,'-o',obj)
    ld=[tools/'ld64.lld','-arch','arm64','-platform_version','2','16.5','16.5','-no_adhoc_codesign']
    classic=[*ld,'-no_fixup_chains']
    flags=['-DBOLT_CLASS_LIBRARY','-DOBJECT_TEST','-DPOOL_TEST']
    cc(dyn/'pools.m','pools.o',*flags,'-fvisibility=hidden','-O0','-fobjc-arc','-fno-objc-exceptions','-fno-exceptions')
    # The export list below controls visibility for the runtime and helpers.
    cc(dyn/'class_runtime.c','runtime.o',*flags,'-Oz')
    cc(here/'helpers.S','helpers.o')
    cc(here/'register_client.S','register_client.o')
    (out/'exports').write_text('\n'.join(IMPORTS)+'\n')
    files=[]
    layouts=[]
    for name,(extra,mode,bad) in BUILDS.items():
        path=out/(name+'.dylib')
        cc(dyn/'classes.m','classes.o',*flags,f'-DEXTRA={extra}',f'-DTEST_MODE={mode}',f'-DBAD_LOAD={bad}')
        call(*classic,'-dylib','-install_name',LIB,'classes.o','pools.o','runtime.o','helpers.o','-exported_symbols_list','exports','-o',path)
        layouts.append(inspect(path,tools))
        data=path.read_bytes()
        files.append((len(data),zlib.crc32(data)))
    need(len(set(layouts))==1 and len(set(files))==len(files),'Unexpected library variants')
    info,sites=layouts[0]
    header=[f'#define CLASS_INFO {info}u','#define CLASS_INIT 32816u','static const ClassFile files[]={']
    header.extend(f'    {{{n}u,{crc}u}},' for n,crc in files)
    # The guest discovers the rebase sites from the library. Give it a
    # count and an ordered checksum for comparison with both host tools.
    checksum=2166136261
    for site in sites: checksum=((checksum^site)*16777619)&0xffffffff
    header+=['};','#define CLASS_SELREFS 0xc310u','#define CLASS_SELECTORS 12u',
             f'#define CLASS_POINTERS {len(sites)}u',f'#define CLASS_SITE_HASH {checksum}u']
    header += [f'#define APP_BINDS {len(IMPORTS)}u',f'#define APP_SELECTORS {len(SELECTORS)}u',
               '#define APP_NAMES { '+', '.join(f'"{name}"' for name in IMPORTS)+' }']
    for key,import_name in [('CACHE','__objc_empty_cache'),('META','_OBJC_METACLASS_$_NSObject'),
                            ('BASE','_OBJC_CLASS_$_NSObject'),('ROOT','_OBJC_CLASS_$_BoltRoot'),
                            ('CHILD','_OBJC_CLASS_$_BoltChild')]:
        header.append(f'#define SLOT_{key} {IMPORTS.index(import_name)}u')
    (out/'class_layout.h').write_text('\n'.join(header)+'\n')
    extra=[]
    if service: extra.append('-DJOB_SERVICE')
    if mach: extra.append('-DMACH_SERVICE')
    if xpc: extra.append('-DXPC_SERVICE')
    cc(here/'client.m','client.o',*flags,*extra)
    call(*ld,'-fixup_chains','-no_data_const','-o','classes','client.o','register_client.o','base.dylib')
    inspect_client(out/'classes',tools,service=service,mach=mach or xpc)
    extra_objects=[]
    runtime_flags=[]
    if layout:
        folder=here.parent/'layout'
        runtime_flags=['-DPAIRED_LAYOUT','-I',folder]
        cc(folder/'runtime.c','layout.o',*runtime_flags,'-I',out)
        extra_objects.append('layout.o')
    cc(usb/'multi/linker.c','linker.o','-DBOLT_CLASS_LIBRARY','-I',here,'-I',out,*runtime_flags)
    call(*classic,'-pagezero_size','0','-headerpad','400','-e','_start','linker.o',*extra_objects,*startup_libs,'-o','linker.lld')
    fixes=subprocess.check_output(['/usr/bin/dyld_info','-fixups',out/'linker.lld'],text=True)
    need(not re.search(r'\b(rebase|bind)\b',fixes),'Interpreter requires self-relocation')
    import sys
    call(sys.executable,'-B',lab/'hakios/kernel/host/llvm/place-kernel.py','--program','linker.lld','dyld.static')
    call(sys.executable,'-B',usb/'dynamic/format.py','dyld.static','dyld')
    for name in ('dyld','classes'): (out/name).chmod(0o700)
