"""Relocate only the SQLite configuration paths reached by the 24A446 startup test."""
import hashlib,json,struct
from inventory import audit
from frameworks import need
from entry_model import branch,page,resolve,export

SQL='/usr/lib/libsqlite3.dylib'
CP='/System/Library/PrivateFrameworks/AppSupport.framework/AppSupport'
CF='/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'
PINS={
    'main':(133,'37115ab6bfbae5608c0c739dbd16f7e602110f41c415b9d1b01fc4e8d2253790'),
    'config':(343,'12a60372de723a40cb0395618a9b2ff8192fb7ba89e8caf256fb771f7ecd6843'),
    'misuse':(5,'febdda096af788ef16e181db81332325d7d673f369448057243629a54327c22b'),
    'report':(18,'dd4241d438ee6d5a56b11c69cda1ff35b241b2f1c1f8ae0c566dfdcf509ee57e'),
    'size':(5,'b40da7e08ffd711fd5bb864beb8eded005821e634b5c186572433ddbf92996f8'),
    'shared':(3,'d19b7632c508a28f73b57fa35ebac81d332d9c39d2db157af34eb02d3e87304a'),
}
LITERALS={'kind':'misuse','format':'%s at line %d of [%.10s]',
          'source':'8fa8248e303219400c646a885e36dfc52eae33d83f4412e3f369b2be5373aapl'}


def inspect(lab,report):
    folder=lab/'storage-lab/userspace'
    c=audit.Cache(folder/'inspect',json.loads((folder/'ipsw.json').read_text()))
    ranges,b={},{}
    def read(key,addr,n):
        raw=c.read(addr,n)
        ranges[key]=[addr,n,audit.mix(audit.SEED,raw)]
        return raw
    def code(key,addr):
        count,digest=PINS[key]
        raw=read(key,addr,4*count)
        need(hashlib.sha256(raw).hexdigest()==digest,'Changed SQLite path '+key)
        b[key]=struct.unpack('<%dI'%count,raw)
        return addr
    def pair(pc,scale=1):
        first,second=struct.unpack('<II',c.read(pc,8))
        return page(pc,first)+scale*((second>>10)&4095)
    def call(pc,image,symbol):
        op=audit.u32(c.read(pc,4),0)
        addr=export(c,image,symbol)
        need(op>>26==37 and resolve(c,pc,op)==addr,'SQLite call '+symbol)
        return addr
    main=code('main',report['sb_entry']['entry'])
    cfg=code('config',call(main+4*128,SQL,'_sqlite3_config'))
    size=code('size',call(main+4*130,CP,'_CPSqliteSetDefaultPageCacheSize'))
    shared=code('shared',call(main+4*132,CP,'_CPSqliteSetDefaultSharedCacheModeEnabledState'))
    w=b['config']
    need(pair(cfg+4*22)==cfg+4*313 and w[313+12]==4*(81-25) and
         branch(cfg+4*93,w[93])==cfg+4*310,'SQLite lookaside table and return')
    misuse=code('misuse',branch(cfg+4*39,w[39]))
    diagnostic=code('report',branch(misuse+16,b['misuse'][4]))
    call(diagnostic+48,SQL,'_sqlite3_log')
    for name,pc in [('kind',misuse+4),('format',diagnostic+40),('source',diagnostic+24)]:
        expected=LITERALS[name].encode()+b'\0'
        need(read(name,pair(pc),len(expected))==expected,'SQLite literal '+name)
    for name,pc,scale,values in [('initialized',cfg,4,(0,)),('lookaside',cfg+4*85,1,(1200,40)),
                                 ('pages',size+8,4,(-1,)),('sharing',shared,4,(0,))]:
        need(read(name,pair(pc,scale),4*len(values))==struct.pack('<%di'%len(values),*values),
             'SQLite initial state '+name)
    return ranges,b


def extend(lab,report,arch,parts):
    ranges,b=inspect(lab,report)
    need(ranges==report['sqlite'],'SQLite inputs changed')
    main,calls,refs=parts['_lab_sb_prefix']
    need(b['main'][:126]==main,'SQLite boundary')
    calls.update({128:'_sqlite3_config',130:'_CPSqliteSetDefaultPageCacheSize',
                  132:'_CPSqliteSetDefaultSharedCacheModeEnabledState'})
    parts['_lab_sb_prefix']=(b['main'],calls,refs)
    # Keep PC-relative branches and the signed jump table at their original
    # distances. Unused case bodies trap instead of calling unbound functions.
    cfg=[0xd4200000]*313
    for start,stop in ((0,28),(32,40),(81,94),(310,313)):
        cfg[start:stop]=b['config'][start:stop]
    diagnostic=list(b['report'])
    if arch=='baseline':
        for words,first in ((cfg,10),(diagnostic,0)):
            need((words[first],words[-1])==(0xd503237f,0xd65f0fff),'SQLite frame')
            words[first],words[-1]=0xd503201f,0xd65f03c0
    parts['_sqlite3_config']=(cfg,{39:'_lab_sql_misuse'},
        {0:('_lab_sql_initialized',8,'read_word'),22:('_lab_sql_cases',17,None),
         85:('_lab_sql_lookaside',9,None)})
    parts['_lab_sql_cases']=(b['config'][313:],{},{})
    parts['_lab_sql_misuse']=(b['misuse'],{4:'_lab_sql_report'},{1:('_lab_sql_kind',2,None)})
    parts['_lab_sql_report']=(diagnostic,{12:'_lab_sql_log'},
                              {6:('_lab_sql_source',8,None),10:('_lab_sql_format',1,None)})
    parts['_CPSqliteSetDefaultPageCacheSize']=(b['size'],{},{2:('_lab_sql_pages',8,'store_arg')})
    parts['_CPSqliteSetDefaultSharedCacheModeEnabledState']=(b['shared'],{},{0:('_lab_sql_sharing',8,'store_arg')})
    parts['_proc_setthread_cpupercent']=parts.pop('_proc_setthread_cpupercent')


def header(ranges):
    rows=''.join(f'    {{{a}ULL,{n},{h}ULL}},\n' for a,n,h in ranges.values())
    return '#define LAB_SQLITE 1\nstatic const uint64_t sqlite_ranges[][3]={\n'+rows+'};\n'


def lines():
    return ['LIBKERNEL SB SQLite 4 configurations, lookaside 0 x 0, page cache 10, shared cache 1',
            'LIBKERNEL SB SQLite 4 distinct argument pairs, 4 late refusals, 4 invalid operations, 4 page limits']


def continuation(cache,entry,result):
    """Resolve the next calls without treating host inspection as guest execution."""
    start=entry+4*133
    raw=cache.read(start,44)
    need(hashlib.sha256(raw).hexdigest()=='72d4dc17595111d618267221b593f66c460187332332b962b6b8fea56323c271',
         'Darwin notification sequence')
    words=struct.unpack('<11I',raw)
    def address(index):
        return page(start+4*index,words[index])+(words[index+1]>>10&4095)
    def pending(index,symbol):
        need(resolve(cache,start+index*4,words[index])==export(cache,CF,symbol),
             'Darwin notification call '+symbol)
        return dict(image=CF,symbol=symbol,executed=False)
    center=pending(0,'_CFNotificationCenterGetDarwinNotifyCenter')
    observer=pending(10,'_CFNotificationCenterAddObserver')
    string,length=struct.unpack('<QQ',cache.read(address(1)+16,16))
    name='com.apple.language.changed'
    need(length==len(name) and cache.read(cache.maps[0][0]+(string&0x3ffffffff),length+1)==name.encode()+b'\0',
         'Darwin notification name')
    callback=address(3)
    need(hashlib.sha256(cache.read(callback,20)).hexdigest()=='3b99ce03602403538c6d11dac54f5e406595dd49e639664023a5096d8e71ab0a',
         'Darwin notification callback')
    observer.update(notification=name,callback=callback)
    result['user_manager'].update(single_stop=133,multi_stop=133)
    configured=[result['next_call'],*result['following_calls']]
    for item in configured:
        item.update(executed=True,provider='relocated startup paths, private state')
    result.update(sqlite=configured,next_call=center,following_calls=[observer])


def verify_controls(lab,work,report):
    import subprocess,tempfile
    from pathlib import Path
    from unittest.mock import patch
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        binary=Path(tmp)/'sqlite-control'
        subprocess.run(['/usr/bin/clang','-std=c11','-Wall','-Werror',Path(__file__).with_name('sqlite_control.c'),
                        '-lsqlite3','-o',binary],check=True)
        subprocess.run([binary],check=True)
    # Corrupt copies of the input bytes. The private system image remains read-only.
    read=audit.Cache.read
    for key,(address,size,_) in report['sqlite'].items():
        def altered(self,base,n):
            data=read(self,base,n)
            if (base,n)!=(address,size): return data
            offset=(313+12)*4 if key=='config' else 0
            return data[:offset]+bytes([data[offset]^1])+data[offset+1:]
        with patch.object(audit.Cache,'read',altered):
            try: inspect(lab,report)
            except ValueError as exc:
                need(str(exc).endswith(' '+key),'Unexpected SQLite control failure '+str(exc))
            else: raise AssertionError('Accepted changed SQLite input '+key)
    print('PASS',len(report['sqlite']),'altered SQLite input ranges rejected')
