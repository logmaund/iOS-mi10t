"""Host control and provider inventory only. No guest loader changes or cache execution."""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys

import swift_witness_audit as witness
from animation_model import KIT
from composition_model import UI
from entry_model import export
from frameworks import need
from startup_source import read_source

CORE = '/usr/lib/swift/libswiftCore.dylib'
PRESPECIALIZED = '/usr/lib/libswiftPrespecialized.dylib'
LEGACY = Path('/Library/Developer/CommandLineTools/usr/lib/swift-5.0/iphoneos/libswiftCore.dylib')
HERE = Path(__file__).resolve().parent


def run(*args):
    return subprocess.check_output(args, text=True).strip()


def digest(file):
    with file.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def host_control(lab, work):
    client = work/'client'
    contract = work/'libWitnessContract.dylib'
    compiler = json.loads((work/'compiler.json').read_text())
    need(compiler['target']['platform'] == 'macosx', 'Host-only control')
    for path, name in [(client, '_swift_getWitnessTable'), (contract, '_swift_conformsToProtocol2')]:
        listing = run(lab/'bin/llvm-objdump', '--macho', '--disassemble', path)
        need(any('bl\t' in row and row.endswith('symbol stub for: ' + name)
                 for row in listing.splitlines()), 'Recheck Swift code generation for ' + name)
        need(CORE in run(lab/'bin/llvm-otool', '-L', path), 'Missing host Swift dependency')
    output = run(client)
    need(output.startswith('PASS macOS Swift') and output == (work/'host.log').read_text().strip(),
         'Mac conformance result')
    print(output)
    print('PASS fixture call sites for witness resolution and dynamic protocol conformance')


def inventory(lab):
    c = read_source(lab, {}, 'Swift provider').cache
    images = {name: c.image(name) for name in (CORE, PRESPECIALIZED, UI, KIT)}
    need(all(m['cpu_subtype'] == 0x80000002 for m in images.values()), 'Review cache target')
    imports = [name for name, kind in images[CORE]['dependencies'] if kind == 'load']
    need(imports == ['/usr/lib/libc++.1.dylib', '/usr/lib/libSystem.B.dylib',
                     '/usr/lib/libobjc.A.dylib', PRESPECIALIZED], 'Changed Swift loader dependencies')
    for name in ('_swift_getWitnessTable', '_swift_conformsToProtocol2'):
        print('FILE ONLY', name, hex(export(c, CORE, name)))
    print('24A446', images[CORE]['uuid'], 'arm64e direct loads', *imports)
    if LEGACY.is_file():
        nm = lab/'bin/llvm-nm'
        provided = set(run(nm, '-j', '--defined-only', LEGACY).splitlines())
        required = set(run(nm, '-j', '-u', LEGACY).splitlines())
        loads = [s.strip().split(' (')[0] for s in run(lab/'bin/llvm-otool', '-L', LEGACY).splitlines()[2:]]
        need('_swift_getWitnessTable' in provided and '_swift_conformsToProtocol2' not in provided
             and len(loads) == 6, 'Review installed compatibility library')
        print('CLT', digest(LEGACY), run('file', '-b', LEGACY))
        print('CLT', len(required), 'undefined names, direct loads', *loads)
        print('CLT witness export present, dynamic control export absent')
    else:
        print('CLT legacy iPhoneOS library unavailable')


def saved_guests(lab):
    p = lab/'storage-lab/pac-kernel'
    source = p/'apple-sb-animation-registry'
    prior = p/'apple-sb-witness-audit'
    replay = json.loads((prior/'replay.json').read_text())
    need(replay['baseline'] == witness.BASE, 'Guest identity')
    for folder, rev in [(source, witness.BASE), (prior, 'dce9559')]:
        m = json.loads((folder/'manifest.json').read_text())
        need(m['source'].startswith(rev), 'Unexpected source')
        for name, row in m['required'].items():
            need(digest(folder/name) == row['sha256'], 'Saved input changed ' + name)
    report = json.loads((source/'reference.json').read_text())
    witness.linked(lab, report)
    checks = []
    for mode, cpus in witness.layout.MATRIX.items():
        witness.guest_inputs(lab, source, mode)
        for phone, cpu in witness.targets(cpus):
            saved = prior/f'{mode}-{phone.name}-{cpu}.log'
            text = saved.read_text().replace('\r', '')
            witness.check_profile(text, phone)
            witness.layout.check(text, mode, report, True)
            need('Swift table unresolved' in text and 'UIView initialization incomplete' in text,
                 'Revisit UIKit status')
            checks.append([mode, phone.name, cpu, 'PASS'])
            print('SAVED', mode, phone.name, cpu, 'startup, lifetime, color checked')
    need(replay['boots'] == checks and len(checks) == 8, 'Incorrect saved boot set')
    witness.verify_panels(prior, composition=True, visibility=True, root=True)
    need(len(replay['frames']) == 40 and all(digest(prior/key) == digest(source/key) == sha
         for key, sha in replay['frames'].items()), 'Review panel provenance')
    print('SAVED 40 identical compositor frames. No new boot or Swift dispatch in guest.')


if __name__ == '__main__':
    os.umask(0o077)
    lab, work = map(Path, sys.argv[1:])
    host_control(lab, work)
    inventory(lab)
    saved_guests(lab)
