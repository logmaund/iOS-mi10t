"""File-level Swift provider comparison and replay of the pinned ARM64 control."""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys

import runpath
from experiment import boot
from paired_import import MATRIX, check_profile, digest, need, targets

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'layout'))
import test_layout  # registers the same cache readers as the paired UI audit
from startup_source import read_source

CORE = '/usr/lib/swift/libswiftCore.dylib'
LEGACY = Path('/Library/Developer/CommandLineTools/usr/lib/swift-5.0/iphoneos/libswiftCore.dylib')


def read(file):
    return json.loads(file.read_bytes())


def provider_requirements(lab, checkpoint):
    host = checkpoint.parent/'apple-sb-runtime-audit'
    bindings = runpath.audit(lab, checkpoint)
    need(bindings == read(checkpoint/'bindings.json'), 'Check the original signed fixtures')
    print(bindings['macResult'])
    print('File identities verified. Host platform', bindings['mac']['platform'],
          'guest platform', bindings['guest']['sibling']['platform'])
    cache = read_source(lab, {}, 'Swift dependencies').cache
    legacy_exports = set(subprocess.check_output(
        [lab/'bin/llvm-nm', '--extern-only', '--defined-only', '-j', LEGACY], text=True).splitlines())
    result = []
    for client in ('client', runpath.LIB):
        text = subprocess.check_output(['/usr/bin/dyld_info', '-imports', host/client], text=True)
        rows = re.findall(r'^\s*0x([0-9A-Fa-f]+)\s+(\S+)\s+\(from ([^)]+)\)', text, re.M)
        need(rows and len(rows) == sum(line.strip().startswith('0x') for line in text.splitlines()),
             'Incomplete import index')
        for index, name, source in rows:
            if source != 'libswiftCore':
                need(client == 'client' and source == 'libWitnessContract', 'Unexpected provider')
                continue
            # These are exported names in a file inventory. Never use an
            # address in the cache or feed a macOS binary to the guest.
            route = cache.route(CORE, name, set())
            result.append(dict(client=client, importIndex=int(index,16), symbol=name,
                               route24A446=route, legacyExport=name in legacy_exports))
    need(len(result) == 12 and len({r['symbol'] for r in result}) == 12, 'Check fixture imports')
    need(all(r['route24A446'] == [] for r in result), 'Recheck missing or indirect symbols')
    need([(r['client'],r['symbol']) for r in result if not r['legacyExport']] ==
         [(runpath.LIB,'_swift_conformsToProtocol2')], 'Review legacy provider')
    need(cache.route(CORE, '_local_missing_dependency_control', set()) is None,
         'Missing export falsely reported')
    print('PASS 12 direct 24A446 file exports, no re-export, missing export rejected')
    print('CLT compatibility library lacks the contract import _swift_conformsToProtocol2')
    print('No runtime ordering or guest symbol failure inferred from the file index')
    return dict(swiftImports=result, legacySHA256=digest(LEGACY), cacheUUID=cache.image(CORE)['uuid'],
                macLoads=bindings['mac']['deps'], contractLoads=bindings['macLibrary']['deps'])


def replay(lab, out):
    work = lab/'storage-lab/pac-kernel/paired-import-rpath'
    need(out.resolve() == out and out.parent == work.parent and
         out.name.startswith('paired-import-provider-audit.stage') and not any(out.glob('*-*.log')),
         'Fresh separate audit stage required')
    manifest = read(work/'manifest.json')
    need(manifest['source'].startswith('b84ffef'), 'Unexpected baseline')
    runpath.verify(lab,work)
    report = provider_requirements(lab,work)
    results = []
    for label in runpath.old.CASES:
        def exercise(pair):
            phone,cpu = pair
            rel = f'profiles/{label}/{phone.name}/virtual.efi'
            image = work/rel
            sha = manifest['required'][rel]['sha256']
            need(digest(image) == sha, 'Changed EFI')
            log = out/f'{label}-{phone.name}-{cpu}.log'
            text = boot(lab,image,cpu,log,memory=phone.memory,seconds=90)
            ram = check_profile(text,phone)
            status = runpath.check(text,label)
            need(digest(image) == sha, 'Image changed during replay')
            return dict(case=label,phone=phone.name,cpu=cpu,ramMiB=ram,status=status,sha256=sha)
        with ThreadPoolExecutor(max_workers=2) as pool:
            for r in pool.map(exercise,targets(MATRIX['baseline'])):
                print('PASS C control',r['case'],r['phone'],r['cpu'],r['status'], flush=True)
                results.append(r)
    need(len(results)==8,'Incomplete replay')
    with (out/'provider.json').open('x') as f:
        json.dump(dict(guest=manifest['source'],control=results,files=report), f, indent=1)


if __name__ == '__main__':
    os.umask(0o077)
    replay(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).absolute())
