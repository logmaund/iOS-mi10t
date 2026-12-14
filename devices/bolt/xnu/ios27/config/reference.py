"""Pack original files verbatim. Independently derive the expected guest transcript."""
from pathlib import Path
from policy import decisions
import plistlib, struct, sys

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'compat'))
from catalog import extract, need

def invalid_jobs():
    base=dict(Label='org.darwin.demo',Program='/bin/test')
    for change in [dict(Label=''),dict(Program='relative'),dict(ProgramArguments=[False]),
                   dict(Disabled=1),dict(MachServices={'bad':[]}),dict(RunAtLoad='true'),
                   dict(KeepAlive=0),dict(LaunchEvents=[]),dict(ThrottleInterval=[])]:
        for fmt in (plistlib.FMT_BINARY,plistlib.FMT_XML):
            yield plistlib.dumps(base|change,fmt=fmt)
    yield plistlib.dumps(dict(Label='missing',ProgramArguments=[]),fmt=plistlib.FMT_BINARY)
    yield plistlib.dumps(base,fmt=plistlib.FMT_BINARY)[:-1]
    yield plistlib.dumps(base,fmt=plistlib.FMT_XML)+b'extra'
    yield plistlib.dumps(base,fmt=plistlib.FMT_XML).replace(
        b'</dict>',b'<key>Label</key><string>duplicate</string></dict>')
    yield plistlib.dumps(base|dict(Options=[[[[True]]]]),fmt=plistlib.FMT_BINARY)[:12]
    yield plistlib.dumps(base|dict(Options=[True]*2050),fmt=plistlib.FMT_BINARY)


def typed(v):
    if v is None:
        yield b'-'
        return
    tags={str:b's',bool:b'b',int:b'i',float:b'r',bytes:b'd',dict:b'm',list:b'a'}
    yield tags[type(v)]
    if isinstance(v,float):
        yield struct.pack('<d',v)
    elif isinstance(v,int):
        yield struct.pack('<Q',v & ((1<<64)-1))
    else:
        yield struct.pack('<Q',len(v))
        if isinstance(v,dict):
            for k,x in v.items():
                yield from typed(k)
                yield from typed(x)
        elif isinstance(v,list):
            for x in v: yield from typed(x)
        else:
            yield v.encode('ascii') if isinstance(v,str) else v


def fields(records):
    for path,job in records.items():
        if path is not None and path.startswith('/'): yield path
        yield job
        yield job['Label']
        yield job.get('Program') or job['ProgramArguments'][0]
        for key in ('ProgramArguments','MachServices','RunAtLoad','Disabled','KeepAlive',
                    'ThrottleInterval','LaunchEvents'):
            yield job.get(key)


def summarize(records):
    h=14695981039346656037
    for v in fields(records):
        for part in typed(v):
            for b in part: h=((h^b)*1099511628211)&0xffffffffffffffff
    jobs=records.values()
    return [
        ('services',sum(len(j.get('MachServices',{})) for j in jobs)),
        ('arguments',sum(len(j.get('ProgramArguments',[])) for j in jobs)),
        ('run at load',sum(j.get('RunAtLoad') is True for j in jobs)),
        ('conditional disabled',sum(isinstance(j.get('Disabled'),dict) for j in jobs)),
        ('keep true',sum(j.get('KeepAlive') is True for j in jobs)),
        ('keep dictionary',sum(isinstance(j.get('KeepAlive'),dict) for j in jobs)),
        ('launch events',sum('LaunchEvents' in j for j in jobs)),
        ('digest',h),*decisions(records)]


def pack(blob):
    return struct.pack('<I',len(blob))+blob


def reference(lab):
    source=lab/'storage-lab/pac-kernel/compat'
    index,files=extract(lab,source)
    catalog=(source/'local/System/Library/xpc/launchd.plist').read_bytes()
    excluded='com.apple.jetsamproperties.D52g.plist'
    need('Label' not in plistlib.loads(files.pop(excluded)),'Expected device properties')
    jobs={k:plistlib.loads(blob) for k,blob in files.items()}
    need(len(index)==729 and len(jobs)==659 and all('Label' in j for j in jobs.values()),
         'Unexpected 24A446 job population')
    invalid=list(invalid_jobs())
    data=bytearray(pack(catalog))
    for group in (files.values(),invalid):
        data+=struct.pack('<I',len(group))
        for b in group: data+=pack(b)
    demo=dict(Label='org.darwin.dual',Program='/bin/peer',RunAtLoad=True,
              Disabled={'#IfFeatureFlagEnabled':'Demo/Active','#Else':True,
                        '#Then':{'#IfFeatureFlagDisabled':'Demo/Paused','#Then':False,'#Else':True}},
              MachServices={'org.darwin.left':True,'org.darwin.right':True,'org.darwin.off':False},
              KeepAlive=dict(AfterInitialDemand=True,PathState={'/demo/ready':True},Crashed=True))
    data+=pack(plistlib.dumps(demo,fmt=plistlib.FMT_BINARY))
    rows=[('catalog',len(index)),*summarize(index),('standalone',len(jobs)),
          ('XML',sum(v.startswith(b'<') for v in files.values())),*summarize(jobs),
          ('rejected',len(invalid)),('project decisions',8)]
    return bytes(data),[f'CONFIG {k} {v}' for k,v in rows]
