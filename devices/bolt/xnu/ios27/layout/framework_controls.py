"""Small, synthetic Mach-O tables for host parser controls."""
from struct import pack_into
from frameworks import (undefined,need,missing_objects,XPC_OBJECT_CALLS,
                        XPC_OBJECT_TYPES,XPC_LOCAL_TYPES,XPC_TRANSFER_CALLS,XPC_TRANSFER_GLOBALS,
                        BOOTSTRAP_CALLS)


def check_object_symbols(name,strong,symbols,calls,transfer,registry):
    """Remove one requirement at a time from this interpreter's measured sets."""
    imports=XPC_OBJECT_CALLS | XPC_OBJECT_TYPES
    local=XPC_LOCAL_TYPES
    functions=XPC_OBJECT_CALLS
    if transfer:
        imports=imports | XPC_TRANSFER_CALLS | XPC_TRANSFER_GLOBALS
        local=local | {'__xpc_type_fd'}
        functions=functions | XPC_TRANSFER_CALLS
    if registry:
        imports=imports | BOOTSTRAP_CALLS
        functions=functions | BOOTSTRAP_CALLS
    cases=0
    for symbol in sorted(imports | local):
        need(missing_objects(strong,symbols-{symbol},calls,transfer,registry)=={symbol},('definition',name,symbol))
        cases+=1
        if symbol in imports:
            need(missing_objects(strong-{symbol},symbols,calls,transfer,registry)=={symbol},('import',name,symbol))
            cases+=1
        if symbol in functions:
            need(missing_objects(strong,symbols,calls-{symbol},transfer,registry)=={symbol},('call',name,symbol))
            cases+=1
    need(cases==(78 if registry else 60 if transfer else 42),'Unexpected number of XPC object controls')
    print(f'PASS {name} {cases} missing XPC imports, definitions or calls detected')


class Sample:
    images={'client':0}

    def __init__(self):
        self.data=bytearray(216)
        pack_into('<II',self.data,16,2,104)
        pack_into('<6I',self.data,32,2,24,160,2,192,24)
        pack_into('<II',self.data,56,11,80)
        pack_into('<II',self.data,80,0,2)
        pack_into('<IBBHQ',self.data,160,1,1,0,0x100,0)
        pack_into('<IBBHQ',self.data,176,6,1,0,0x240,0)
        self.data[193:204]=b'_one\0_two2\0'

    def image(self,path):
        return dict(linkedit=(160,56,160,56),dependencies=[('a','load'),('b','upward')])

    def read(self,start,n):
        assert 0<=start<=start+n<=len(self.data)
        return bytes(self.data[start:start+n])

    def route(self,dep,symbol,seen):
        return {('a','_one'):[],('b','_two2'):[('L','lib'),('S','leaf')]}.get((dep,symbol))


def check_tables():
    rows=list(undefined(Sample(),'client'))
    need([(r['weak'],r['provider']) for r in rows]==[(False,'a'),(True,'leaf')],'Sample routes')
    changes=[(36,0),(40,159),(44,4),(52,25),(52,11),(56,2),(80,1),(84,4097),
             (160,24),(164,15),(166,1),(167,0),(167,3),(168,1),(182,0x41),(193,65),(203,65)]
    for index,value in changes:
        sample=Sample()
        pack_into('<I' if index<160 else '<B',sample.data,index,value)
        try: list(undefined(sample,'client'))
        except ValueError: continue
        raise AssertionError((index,value))
    print(f'PASS {len(changes)} malformed or unresolved import tables rejected')


def check_string_symbols(name,imports,symbols,calls):
    from frameworks import STRING_API,missing_strings
    check_api(name,imports,symbols,calls,STRING_API,missing_strings,96,'string')


def check_system_symbols(name,imports,symbols,calls):
    from frameworks import SYSTEM_API,missing_system
    check_api(name,imports,symbols,calls,SYSTEM_API,missing_system,91,'system')
    rejected=0
    for key,table in imports.items():
        for i,row in enumerate(table['imports']):
            if row['symbol'] not in SYSTEM_API: continue
            for change in ({'weak':True},{'provider':'/wrong/library.dylib'}):
                rows=table['imports'].copy()
                rows[i]={**row,**change}
                bad={**imports,key:{'imports':rows}}
                need(missing_system(bad,symbols,calls)=={row['symbol']},(name,key,change,row['symbol']))
                rejected+=1
    need(rejected==86,'Unexpected system import metadata count')
    print(f'PASS {name} {rejected} weak or wrong-provider system imports rejected')


def check_api(name,imports,symbols,calls,api,missing,expected,label):
    cases=0
    for symbol in sorted(api):
        need(missing(imports,symbols-{symbol},calls)=={symbol},('definition',name,symbol))
        need(missing(imports,symbols,calls-{symbol})=={symbol},('branch',name,symbol))
        cases+=2
        for key,table in imports.items():
            rows=[row for row in table['imports'] if row['symbol']!=symbol]
            if len(rows)==len(table['imports']): continue
            change={**imports,key:{'imports':rows}}
            need(missing(change,symbols,calls)=={symbol},('import',key,name,symbol))
            cases+=1
    need(cases==expected,'Unexpected number of '+label+' checks')
    print(f'PASS {name} {cases} missing {label} imports, definitions or calls detected')


def check_objc_symbols(name,imports,symbols,refs,calls):
    from frameworks import missing_objc,OBJC_API,OBJC_DATA
    check_runtime_symbols(name,imports,symbols,refs,calls,missing_objc,OBJC_API,OBJC_DATA,246,'Objective-C')


def check_tag_symbols(name,imports,symbols,refs,calls):
    from frameworks import missing_tags,TAG_API,TAG_DATA
    check_runtime_symbols(name,imports,symbols,refs,calls,missing_tags,TAG_API,TAG_DATA,33,'tagged')


def check_runtime_symbols(name,imports,symbols,refs,calls,missing,api,data,count,label):
    rejected=0
    for symbol in sorted(api):
        need(missing(imports,symbols-{symbol},refs,calls)=={symbol},('definition',name,symbol))
        need(missing(imports,symbols,refs-{symbol},calls)=={symbol},('reference',name,symbol))
        rejected+=2
        if symbol not in data:
            need(missing(imports,symbols,refs,calls-{symbol})=={symbol},('call',name,symbol))
            rejected+=1
    for key,table in imports.items():
        for i,row in enumerate(table['imports']):
            if row['symbol'] not in api: continue
            for change in (None,{'weak':True},{'provider':'/wrong/library.dylib'}):
                rows=table['imports'].copy()
                if change is None: rows.pop(i)
                else: rows[i]={**row,**change}
                bad={**imports,key:{'imports':rows}}
                need(missing(bad,symbols,refs,calls)=={row['symbol']},(key,name,change,row['symbol']))
                rejected+=1
    need(rejected==count,'Unexpected '+label+' check count')
    print(f'PASS {name} {rejected} {label} symbol, reference, call or import defects detected')
