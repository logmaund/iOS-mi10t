"""Read the pinned local configuration as data. No executable from iOS enters the guest."""
import hashlib, plistlib, struct, subprocess, sys
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'bplist'))
from test_binary import jobs, need

INDEX='c4c3d1afdf262ec05eae4d460bafd386553e80ff094ab0bcaa34eb4ff4b2b2f0'
FILES='08e3f4812866f9a886b4805545aea5773a52cea39b0b398379adea7b8c16383f'
MAIN='/System/Library/LaunchDaemons/'
REQUIRED={'Label','Disabled','MachServices','RunAtLoad','ThrottleInterval','KeepAlive'}
CACHE='/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e'


def extract(lab,work):
    folder=work/'local/System/Library'
    if not folder.exists():
        image=lab/'ios-inputs/24A446/images/system.dmg'
        with TemporaryDirectory(dir=work) as temp:
            subprocess.run(['7zz','x','-y',image,'System/Library/LaunchDaemons/*.plist',
                            'System/Library/xpc/launchd.plist'],cwd=temp,check=True)
            Path(temp).rename(work/'local')
    index=(folder/'xpc/launchd.plist').read_bytes()
    files={f.name:f.read_bytes() for f in sorted((folder/'LaunchDaemons').glob('*.plist'))}
    values=b''.join(k.encode()+b'\0'+hashlib.sha256(v).digest() for k,v in files.items())
    need(hashlib.sha256(index).hexdigest()==INDEX and hashlib.sha256(values).hexdigest()==FILES,
         'Configuration changed, review pinned 24A446 inputs')
    return plistlib.loads(index)['LaunchDaemons'],files


def program(job):
    return job.get('Program') or (job.get('ProgramArguments') or [''])[0]


def summary(group):
    records=list(group.values())
    keys=Counter(k for job in records for k in job)
    return dict(entries=len(records),keys=dict(keys.most_common()),
                multi_service=sum(len(j.get('MachServices',{}))>1 for j in records),
                multi_argument=sum(len(j.get('ProgramArguments',[]))>1 for j in records),
                at_load_true=sum(j.get('RunAtLoad') is True for j in records),
                keep_alive=dict(Counter(type(j['KeepAlive']).__name__ for j in records if 'KeepAlive' in j)),
                missing_binary_fields=sum(not REQUIRED<=j.keys() for j in records))


def corpus(lab,work):
    index,files=extract(lab,work)
    raw={MAIN+k:v for k,v in files.items() if 'Label' in plistlib.loads(v)}
    disk={k:plistlib.loads(v) for k,v in raw.items()}
    need(len(disk)==659 and len(index)==729 and disk.keys()=={k for k in index if k.startswith(MAIN)},
         'Launch job inventory')
    changed={k:sorted(f for f in disk[k].keys()|index[k].keys() if disk[k].get(f)!=index[k].get(f))
             for k in disk if disk[k]!=index[k]}
    report=dict(standalone=summary(disk),catalog=summary(index),different_fields=changed,
                directories=dict(Counter(str(Path(k).parent) for k in index)))
    # Keep standalone bytes intact. Re-encode each indexed dictionary independently.
    groups=[list(raw.values()),[plistlib.dumps(index[k],fmt=plistlib.FMT_BINARY,sort_keys=False)
                               for k in sorted(index)],
            [*(p.read_bytes() for p in sorted((here.parent/'plist/jobs/primary').glob('*.plist'))),
             *jobs().values()]]
    data=bytearray()
    for group in groups:
        data+=struct.pack('<I',len(group))
        for blob in group:
            job=plistlib.loads(blob)
            label=job['Label'].encode()+b'\0'
            path=program(job).encode()+b'\0'
            need(len(label)<=128 and len(path)<=256 and len(blob)<=256*1024,'Record bounds')
            data+=struct.pack('<III',len(label),len(path),len(blob))+label+path+blob
    report['corpus_sha256']=hashlib.sha256(data).hexdigest()
    return bytes(data),report
