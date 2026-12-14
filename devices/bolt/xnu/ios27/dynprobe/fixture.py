"""Build only project-owned ARM64e fixture images and a fixed ARM64e interpreter."""
from pathlib import Path
import os, re, struct, subprocess, sys, zlib

here=Path(__file__).resolve().parent
auth=here.parent/'authlink'
sys.path.insert(0,str(auth))
from profiles import compare, decode, imports, macho, need
from native import basic, inventory, slots

# Empty link-time interface required by the Apple linker. There are no
# imported system symbols or runtime system libraries in this freestanding test.
STUB="""--- !tapi-tbd
tbd-version: 4
targets: [ arm64e-ios ]
install-name: '/usr/lib/libSystem.B.dylib'
exports: []
...
"""
SYSTEM=('/usr/lib/libSystem.B.dylib','load')
PROBE='/usr/lib/libProbe.dylib'


def plan(tools,out,profiles,dependency,roots):
    def symbols(path):
        text=subprocess.check_output([tools/'llvm-nm','-n',path],text=True)
        return {name:int(value,16) for value,name in re.findall(r'^([0-9a-fA-F]+) [TtSs] (_\w+)$',text,re.M)}
    app=out/'app'
    data=app.read_bytes()
    info=macho(data)
    need(info['kind']==2 and info['entry']=='LC_MAIN' and info['interpreter']=='/usr/lib/dyld','Executable')
    need(info['dependencies']==[SYSTEM,(dependency,'load')]+[(name,'load') for name in roots],'Application dependencies')
    need(info['fixups']==(49152,112),'App chain layout')
    need(sorted(imports(data,info))==[(dependency,'_bolt_bias',False),(dependency,'_bolt_value',False)],'Imports')
    need(compare(app)==basic+profiles,'Required authenticated slots')
    syms=symbols(app)
    base=syms['__mh_execute_header']
    local=syms['_adjust']
    table=syms['_table']
    need(base==0x100000000 and table-base==32768 and syms['_main']-base==16384,'App layout')
    need(49152<len(data)<=65536 and info['fixups'][0]==49152,'App linkedit')
    targets=['_bolt_value','_bolt_value','_bolt_bias',local,local,local,syms['_local_bias']]
    symbols_by_policy={('bind','IA'):'_bolt_value',('bind','DA'):'_bolt_bias',
                       ('rebase','IA'):local,('rebase','DA'):syms['_local_bias']}
    targets.extend(symbols_by_policy[p[:2]] for p in profiles)
    need(decode(data)=={table+i*8:(profile,targets[i],False) for i,profile in enumerate(basic+profiles)},'App fixups')
    values=dict(APP_SIZE=len(data),APP_CRC=zlib.crc32(data),TABLE_OFFSET=table-base,
                ENTRY_OFFSET=syms['_main']-base,ADJUST_OFFSET=local-base,
                LOCAL_BIAS_OFFSET=syms['_local_bias']-base)
    if roots:
        receipt=syms['_receipt']-base
        need(table-base+212*8<=receipt<=49152-4 and receipt%4==0,'Receipt layout')
        values['RECEIPT_OFFSET']=receipt
    for bias in (2,4):
        path=out/f'libProbe{bias}.dylib'
        raw=path.read_bytes()
        meta=macho(raw)
        need(meta['id']==PROBE and meta['kind']==6 and meta['dependencies']==[SYSTEM],'Library identity')
        need(not imports(raw,meta) and not meta['chains'] and 32768<len(raw)<=49152,'Library layout')
        need(meta['exports']==(32816,64),'Fixture export trie layout')
        exports=subprocess.check_output(['/usr/bin/dyld_info','-exports',path],text=True)
        names=symbols(path)
        for symbol,key in [('_bolt_value','VALUE_OFFSET'),('_bolt_bias','BIAS_OFFSET')]:
            offset=names[symbol]
            need(re.search(rf'^\s*0x{offset:08X}\s+{symbol}$',exports,re.M|re.I),'Export mismatch')
            need(16384<=offset<32768 and offset%4==0,'Provider layout')
            values[f'LEAF{bias}_{key}']=offset
        need(values.setdefault('LIB_SIZE',len(raw))==len(raw),'Library length')
        values[f'LEAF{bias}_CRC']=zlib.crc32(raw)
    need(values['LEAF2_VALUE_OFFSET']!=values['LEAF4_VALUE_OFFSET'],'Expected relocated function')
    other=(out/'libProbe6.dylib').read_bytes()
    need(len(other)==values['LIB_SIZE'] and zlib.crc32(other) not in
         (values['LEAF2_CRC'],values['LEAF4_CRC']),'Wrong-library control')
    need(values['LEAF2_CRC']!=values['LEAF4_CRC'],'Identical providers')
    need(all(16384<=values[k]<32768 for k in ('ADJUST_OFFSET','LOCAL_BIAS_OFFSET')),'Local layout')
    words=struct.unpack_from('<212Q',data,table-base)
    header=''.join(f'#define {k} {n}u\n' for k,n in values.items())
    header+='static const uint64_t expected[]={'+','.join(hex(v)+'ULL' for v in words)+'};\n'
    (out/'plan.h').write_text(header)


def build(lab,out,*,via_relay=False,initializers=False,classes=False,objects=False,pools=False,threads=False,tls=False,cleanup=False,layout=False,startup_libs=()):
    need(sum((via_relay,initializers,classes,objects,pools,threads,tls,cleanup))<=1,"Separate test suites")
    out.mkdir(parents=True,exist_ok=True)
    tools=lab/'bin'
    def call(*args):
        subprocess.run(args,cwd=out,check=True)
    def cc(unit,obj,*more):
        call(tools/'clang','-target','arm64e-apple-ios16.5','-ffreestanding','-O2','-fno-stack-protector',
             '-fno-builtin','-Wall','-Wextra','-Werror',*more,'-c',unit,'-o',obj)
    ld=['/usr/bin/ld','-arch','arm64e','-platform_version','ios','16.5','16.5','-fixup_chains']
    (out/'libSystem.tbd').write_text(STUB)
    (out/'order').write_text('_bolt_provider\n')
    for bias in (2,4,6):
        order=['-order_file','order'] if bias==4 else []
        cc(auth/'leaf.c',f'leaf{bias}.o',f'-DBOLT_BIAS={bias}')
        call(*ld,'-L.','-lSystem','-dylib','-install_name',PROBE,*order,f'leaf{bias}.o','-o',f'libProbe{bias}.dylib')
    profiles=sorted(inventory(lab))
    need(len(profiles)==205 and sum(p[0]=='bind' for p in profiles)==7,'Profile inventory changed')
    (out/'slots.inc').write_text(''.join(slots(profiles)))
    sources={('bind','IA'):'fn',('bind','DA'):'imported_data',
             ('rebase','IA'):'local',('rebase','DA'):'local_data'}
    (out/'assign.inc').write_text(''.join(
        f'slots->slot{i}={sources[p[:2]]};\n' for i,p in enumerate(profiles)))
    target,dependency,flags=['libProbe2.dylib'],PROBE,[]
    roots=[]
    if classes or objects or pools or threads or tls or cleanup:
        import class_probe
        suite=next(name for name,active in [('objc',classes),('objects',objects),
                                             ('pools',pools),('threads',threads),('tls',tls),('cleanup',cleanup)] if active)
        flags=['-DCLASS_TEST',*class_probe.compile_flags(suite)]
        roots=[class_probe.LIB]
        target+=class_probe.link(lab,out,here,cc,ld,call,SYSTEM,suite)
    if initializers:
        import startup
        flags=['-DSTARTUP_TEST']
        roots=startup.ROOTS
        target+=startup.link(lab,out,here,cc,ld,call,SYSTEM)
    cc(here/'app.c','app.o','-I',out,*flags)
    if via_relay:
        import relay
        target=relay.link(out,here,cc,ld,call,SYSTEM,PROBE)
        dependency,flags=relay.RELAY,['-DRELAY_TEST']
    call(*ld,'-L.','-lSystem','app.o',*target,'-o','app')
    plan(tools,out,profiles,dependency,roots)
    extra_objects=[]
    if layout:
        folder=here.parent/'layout'
        flags.extend(['-DPAIRED_LAYOUT','-I',folder])
        cc(folder/'runtime.c','layout.o','-I',out,'-I',lab/'hakios/tools/qemu-init',*flags)
        extra_objects.append('layout.o')
    cc(here/'loader.c','loader.o','-I',out,'-I',lab/'hakios/tools/qemu-init',*flags)
    call(*ld,'-dylinker','-e','_start','loader.o',*extra_objects,*startup_libs,'-o','dyld')
    loader=(out/'dyld').read_bytes()
    meta=macho(loader)
    need(meta['kind']==7 and meta['entry']=='LC_UNIXTHREAD' and not meta['dependencies'] and
         not imports(loader,meta) and not meta['chains'],'Expected independent interpreter')
    for target,ops in [('app',('blraa','blraaz','autda')),('dyld',('pacia','pacda'))]:
        listing=subprocess.check_output([tools/'llvm-objdump','-d',out/target],text=True)
        for op in ops:
            need(re.search(r'\b'+op+r'\b',listing),'Missing '+op)
    print('PASS ARM64e executable, two providers, negative control and interpreter',flush=True)


if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    build(lab,lab/'storage-lab/pac-kernel/dynprobe/full')
