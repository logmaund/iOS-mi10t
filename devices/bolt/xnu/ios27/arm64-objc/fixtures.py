"""Build and verify the project's fixed ARM64 class libraries and test interpreter."""
from pathlib import Path
import re, struct, subprocess, zlib

here=Path(__file__).resolve().parent
dyn=here.parent/'dynprobe'
usb=here.parents[1]/'usb-log'
LIB='/usr/lib/libClasses.dylib'
BUILDS={'base':(2,0,0),'changed':(4,0,0),'held':(2,3,0),'early':(2,4,0),'badload':(2,0,1)}

def need(ok,message):
    if not ok: raise ValueError(message)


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
    need(sections[b'__objc_classlist']==(32768,16) and sections[b'__objc_nlclslist']==(32784,16)
         and sections[b'__mod_init_func']==(32800,8) and sections[b'__objc_data']==(49152,160),
         'Expected two classes and a single initializer')
    listing=subprocess.check_output(['/usr/bin/dyld_info','-fixups','-objc','-inits','-exports',path],text=True)
    rows=re.findall(r'(0x\w+)\s+rebase\s+(0x\w+)',listing)
    records={int(k,16):int(v,16) for k,v in rows}
    other=subprocess.check_output([tools/'llvm-objdump','--macho','--rebase',path],text=True)
    sites=tuple(int(s,16) for s in re.findall(r'(0x\w+)\s+pointer',other))
    need(len(rows)==len(records)==47 and sites==tuple(sorted(records)),'LLVM and dyld rebase agreement')
    for site,target in records.items():
        need(32768<=site<65536 and site%8==0 and 16384<=target<65536 and
             struct.unpack_from('<Q',data,site)[0]==target,'Metadata pointer')
    root,child=records[32768],records[32776]
    need((root,child)==(49152,49232)==(records[32784],records[32792]) and
         records[child+8]==root and records[records[child]+8]==records[root],'Class ancestry')
    start,n=sections[b'__text']
    need(start==16384 and start+n<=32768 and start<=records[32800]<start+n,'Code bounds')
    need(re.search(fr'0x{records[32800]:08X}\s+_class_init',listing) and
         re.search(r'0x[0-9A-Fa-f]+\s+_run_probe',listing),'Constructor and export')
    for method in ('+[BoltRoot load]','+[BoltChild load]','-[BoltRoot dealloc]',
                   '-[BoltRoot probe:]','-[BoltChild probe:]','-[BoltRoot bias:]'):
        need(method in listing,method)
    return info,sites


def build(lab,out):
    out.mkdir(parents=True,exist_ok=True)
    tools=lab/'bin'
    def call(*args): subprocess.run(args,cwd=out,check=True)
    def cc(unit,obj,*opts):
        call(tools/'clang','-target','arm64-apple-ios16.5','-O2','-ffreestanding','-fno-stack-protector',
             '-fno-builtin','-Wall','-Wextra','-Werror','-I',lab/'hakios/tools/qemu-init',*opts,'-c',unit,'-o',obj)
    ld=[tools/'ld64.lld','-arch','arm64','-platform_version','2','16.5','16.5','-no_adhoc_codesign','-no_fixup_chains']
    flags=['-fvisibility=hidden','-DBOLT_CLASS_LIBRARY','-DOBJECT_TEST','-DPOOL_TEST']
    cc(dyn/'pools.m','pools.o',*flags,'-O0','-fobjc-arc','-fno-objc-exceptions','-fno-exceptions')
    cc(dyn/'class_runtime.c','runtime.o',*flags)
    files=[]
    layouts=[]
    for name,(extra,mode,bad) in BUILDS.items():
        path=out/(name+'.dylib')
        cc(dyn/'classes.m','classes.o',*flags,f'-DEXTRA={extra}',f'-DTEST_MODE={mode}',f'-DBAD_LOAD={bad}')
        call(*ld,'-dylib','-install_name',LIB,'classes.o','pools.o','runtime.o','-o',path)
        layouts.append(inspect(path,tools))
        data=path.read_bytes()
        files.append((len(data),zlib.crc32(data)))
    need(len(set(layouts))==1 and len(set(files))==len(files),'Unexpected library variants')
    info,sites=layouts[0]
    header=[f'#define CLASS_INFO {info}u','#define CLASS_INIT 32800u','static const ClassFile files[]={']
    header.extend(f'    {{{n}u,{crc}u}},' for n,crc in files)
    # The guest discovers the sites from the library. Give it only the
    # count and an ordered checksum of the host tools' independent results.
    checksum=2166136261
    for site in sites: checksum=((checksum^site)*16777619)&0xffffffff
    header+=['};',f'#define CLASS_POINTERS {len(sites)}u',f'#define CLASS_SITE_HASH {checksum}u']
    (out/'class_layout.h').write_text('\n'.join(header)+'\n')
    cc(here/'client.c','client.o')
    call(*ld,'-o','classes','client.o','base.dylib')
    cc(usb/'multi/linker.c','linker.o','-DBOLT_CLASS_LIBRARY','-I',here,'-I',out)
    call(*ld,'-pagezero_size','0','-headerpad','400','-e','_start','linker.o','-o','linker.lld')
    import sys
    call(sys.executable,'-B',lab/'hakios/kernel/host/llvm/place-kernel.py','--program','linker.lld','dyld.static')
    call(sys.executable,'-B',usb/'dynamic/format.py','dyld.static','dyld')
    for name in ('dyld','classes'): (out/name).chmod(0o700)
