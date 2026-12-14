"""Create a whole-library re-export followed by two named re-exports."""
import shutil
import zlib
from profiles import imports, macho, need
from audit import cut, lookup

RELAY='/usr/lib/libRelay.dylib'
BRIDGE='/usr/lib/libBridge.dylib'


def link(out,here,cc,ld,call,system,probe):
    cc(here/'relay.c','relay.o')
    shutil.copyfile(out/'libProbe2.dylib',out/'libProbe.dylib')
    flags=[*ld,'-L.','-lSystem','-dylib','-install_name']
    lines=[]
    def check(name,identity,dep,mode,fields):
        data=(out/name).read_bytes()
        meta=macho(data)
        need(meta['kind']==6 and meta['id']==identity,'Relay identity')
        need(meta['dependencies']==[system,(dep,mode)],'Relay dependencies')
        need(not imports(data,meta) and not meta['chains'],'Relay is not metadata-only')
        trie=cut(data,*meta['exports'])
        for symbol in ('_bolt_value','_bolt_bias'):
            expected=(2,'') if symbol in fields else None
            need(lookup(trie,symbol)==expected,'Unexpected re-export '+symbol)
        stem=name.split('.')[0].upper()
        lines.extend([f'#define {stem}_SIZE {len(data)}u',f'#define {stem}_CRC {zlib.crc32(data)}u'])
    for name,fields in [('libBridge.dylib',['_bolt_value','_bolt_bias']),('partial.dylib',['_bolt_value'])]:
        symbols=name+'.txt'
        (out/symbols).write_text(''.join(s+'\n' for s in fields))
        call(*flags,BRIDGE,'relay.o','libProbe.dylib','-reexported_symbols_list',symbols,'-o',name)
        check(name,BRIDGE,probe,'load',fields)
    for name,mode in [('libRelay.dylib','reexport'),('ordinary.dylib','load')]:
        extra=['-reexport_library'] if mode=='reexport' else []
        call(*flags,RELAY,'relay.o',*extra,'libBridge.dylib','-o',name)
        check(name,RELAY,BRIDGE,mode,[])
    (out/'routes.h').write_text('\n'.join(lines)+'\n')
    return ['-L.','-no_implicit_dylibs','libRelay.dylib']


def scenarios():
    # Each failure keeps a valid provider present so a name-only search would
    # incorrectly succeed. The executable still imports only through libRelay.
    base={'libRelay.dylib':'libRelay.dylib','libBridge.dylib':'libBridge.dylib',
          'libProbe.dylib':'libProbe2.dylib'}
    first='DYN whole-library re-export'
    second='DYN two named re-exports'
    return {
        'base':(base,57,[first,second]),
        'changed':(dict(base,**{'libProbe.dylib':'libProbe4.dylib'}),61,[first,second]),
        'ordinary':(dict(base,**{'libRelay.dylib':'ordinary.dylib'}),120,[]),
        'partial':(dict(base,**{'libBridge.dylib':'partial.dylib'}),121,[first]),
        'missing':({k:v for k,v in base.items() if k!='libBridge.dylib'},122,[first]),
    }
