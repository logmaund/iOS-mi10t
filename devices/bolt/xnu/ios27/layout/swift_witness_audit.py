"""24A446 linked descriptor evidence and fresh paired replay. No Swift dispatch."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import test_layout as layout
from animation_model import KIT, inspect
from composition_model import UI
from entry_model import export
from experiment import boot
from frameworks import need
from panel_capture import capture_boot, verify_panels
from phone_pair import check_profile, targets
from startup_source import read_source

BASE = '4501f228aa534bef5ff8dcc20a2491cc7383169f'
# Relative references from __TEXT, pinned to the original linked sections.
INDEX = {
    (UI, '__swift5_proto'): 'ada3ed6403c57da8abfd450ad3a6c56ddea4cd1855adfc04fba44c19681e2c12',
    (UI, '__swift5_types'): '41084a3fa83364dbb2c060afea217cbcbf26dc052cebca80b05cfdb6d2effd3b',
    (KIT, '__swift5_protos'): '6d367478817833375481b6ded604716fbc0b985015150ccf14ae81efb65e8458',
    (KIT, '__swift5_types'): 'd2092a77a66f0731d140c627d498bf73f706d4401815f923839a9a3f3db92503',
}


def records(s, image, section):
    base = s.cache.images[image]
    pc, end = base + 32, base + 32 + s.u(base + 20)
    matches = []
    for _ in range(s.u(base + 16)):
        size = s.u(pc + 4)
        need(8 <= size <= end - pc, 'Bad load command')
        if s.u(pc) == 0x19:
            need(size >= 72 and size == 72 + s.u(pc + 64)*80, 'Bad segment')
            for item in range(pc + 72, pc + size, 80):
                names = struct.unpack('<16s16s', s.cache.read(item, 32))
                if tuple(n.rstrip(b'\0') for n in names) == (section.encode(), b'__TEXT'):
                    matches.append((s.q(item + 32), s.q(item + 40)))
        pc += size
    need(pc == end and len(matches) == 1, 'Missing or ambiguous section')
    start, length = matches[0]
    need(0 < length <= 65536 and not length % 4, 'Index size')
    data = s.cache.read(start, length)
    need(hashlib.sha256(data).hexdigest() == INDEX[image, section], section)
    return [start + 4*i + delta for i, (delta,) in enumerate(struct.iter_unpack('<i', data))]


def linked(lab, report):
    s = read_source(lab, {}, 'Swift conformance audit')
    verified = inspect(lab, report)
    need(verified == report['animation_registry'], 'Changed registration source')
    r = verified['ranges']
    desc, host, receiver, protocol = [r[k][0] for k in
        ('descriptor', 'definition_info', 'registry_info', 'protocol')]
    definitions = records(s, UI, '__swift5_types')
    registries = records(s, KIT, '__swift5_types')
    protocols = records(s, KIT, '__swift5_protos')
    conformances = records(s, UI, '__swift5_proto')
    need(definitions.count(host) == registries.count(receiver) == protocols.count(protocol) ==
         conformances.count(desc) == 1, 'Ambiguous registration identity')
    # Direct Swift type descriptor records only. Relative references are
    # file identities. They are never converted into runtime pointers.
    def relative(pc):
        return pc + struct.unpack('<i', s.cache.read(pc, 4))[0]
    def matching(index, type_info, expected_protocol):
        result = []
        for record in index:
            if s.u(record + 12) & 0x38 or relative(record + 4) != type_info:
                continue
            # Resolve the protocol independently of the expected caller.
            # Indirect references use the existing file metadata reader.
            ref = relative(record)
            declared = s.ptr(ref - 1) if ref & 1 else ref
            if declared == expected_protocol:
                result.append(record)
        return result

    candidates = [d for d in conformances if not s.u(d + 12) & 0x38 and relative(d + 4) == host]
    need(candidates == [desc], 'Unexpected UIKit type candidates')
    need(matching(conformances, host, protocol) == [desc], 'Missing caller conformance')
    other = next(p for p in protocols if p != protocol)
    need(not matching(conformances, receiver, protocol) and not matching(conformances, host, other),
         'Receiver or protocol confused with definition')
    need(not matching([d for d in conformances if d != desc], host, protocol), 'Missing descriptor accepted')
    # Require an independent positive lookup, so the query cannot be
    # satisfied by recognizing just the expected definition address.
    second = next(d for d in conformances
                  if not s.u(d + 12) & 0x38 and relative(d + 4) in definitions
                  and relative(d + 4) != host and not s.u(d) & 1)
    peer, local_protocol = relative(second + 4), relative(second)
    need(local_protocol != protocol and matching(conformances, peer, local_protocol) == [second]
         and not matching(conformances, peer, protocol), 'Independent type/requirement pair')
    print('PASS independent direct protocol record', hex(second), 'and cross-pair rejection')
    need(s.q(r['witness_slot'][0]) == 0 and s.u(desc + 8) == 0, 'Recheck runtime table availability')
    sym = export(s.cache, '/usr/lib/swift/libswiftCore.dylib', '_swift_getWitnessTable')
    print('PASS linked UIKit descriptor', hex(desc), 'in', len(conformances),
          'records, exact definition and protocol, three requirements')
    print('PASS static wrong type, wrong protocol and missing record excluded')
    print('STOP Swift resolver export', hex(sym), 'in read-only cache, empty disk slot, no table claimed')


def guest_inputs(lab, source, mode):
    root = source / mode
    image = (root / 'root.img').read_bytes()
    fixtures = root / 'vm/fixtures'
    binaries = sorted(f for name in ('bin', 'usr/lib') for f in (fixtures / name).iterdir())
    need(len(binaries) == (5 if mode == 'baseline' else 7), 'Changed fixture set')
    for file in binaries:
        need(image.count(file.read_bytes()) == 1, 'Guest binary embedding ' + file.name)
        names = subprocess.check_output([lab/'bin/llvm-nm', '--defined-only', file], text=True)
        libs = subprocess.check_output([lab/'bin/llvm-otool', '-L', file], text=True)
        need('_swift_getWitnessTable' not in names and 'libswiftCore' not in libs,
             'Revisit Swift guest provider')
        if file.name == 'dyld':
            need('_lab_animation_range' in names and file.read_bytes() == (root/'build/dyld').read_bytes(),
                 'Unexpected guest interpreter')
    print('PASS', mode, len(binaries), 'embedded fixture binaries, no linked Swift provider')


def replay(lab, out):
    source = lab/'storage-lab/pac-kernel/apple-sb-animation-registry'
    manifest = json.loads((source/'manifest.json').read_text())
    need(manifest['source'] == BASE and out.resolve() == out and out.parent == source.parent
         and out.name.startswith('apple-sb-witness-audit.stage'), 'Expected separate audit stage')
    need(not any(out.glob('*.png')) and not any(out.glob('*-*.log')), 'Fresh output required')
    def verify_inputs():
        for key, record in manifest['required'].items():
            need(layout.digest(source/key) == record['sha256'], 'Changed baseline ' + key)
    verify_inputs()
    report = json.loads((source/'reference.json').read_text())
    linked(lab, report)
    for mode in layout.MATRIX:
        guest_inputs(lab, source, mode)
    disk = lab/'ios-inputs/24A446/images/cryptex-system.dmg'
    need(layout.digest(disk) == layout.DISK_SHA, 'Cache disk mismatch')
    # Reuse the paired runner's already packaged images. The normal prepare
    # step would build another copy of each identical panel loader.
    def run(target):
        phone, cpu = target
        efi = source/'profiles'/mode/phone.name/'virtual.efi'
        log = out/f'{mode}-{phone.name}-{cpu}.log'
        text = capture_boot(boot, lab, efi, cpu, log, phone, disk, 180)
        check_profile(text, phone)
        layout.check(text, mode, report, True)
        need(text.count('ROOTINIT guest first definition stable, invalid bindings rejected, Swift table unresolved') == 1
             and 'UIView initialization incomplete' in text, 'Unexpected Swift boundary')
        return [mode, phone.name, cpu, 'PASS']
    results = []
    for mode, cpus in layout.MATRIX.items():
        with ThreadPoolExecutor(max_workers=2) as pool:
            for result in pool.map(run, targets(cpus)):
                print(*result, flush=True)
                results.append(result)
    verify_panels(out, composition=True, visibility=True, root=True)
    frames = {f.name: layout.digest(f) for f in out.glob('*.png')}
    need(len(results) == 8 and len(frames) == 40 and
         frames == {f.name: layout.digest(f) for f in source.glob('*.png')}, 'Replay pixels')
    verify_inputs()
    need(layout.digest(disk) == layout.DISK_SHA, 'Cache disk changed')
    print('PASS eight original guests, 40 identical compositor frames, baseline intact')
    with (out/'replay.json').open('x') as f:
        json.dump(dict(baseline=BASE, disk=layout.DISK_SHA, boots=results, frames=frames), f, indent=1)


if __name__ == '__main__':
    os.umask(0o077)
    replay(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).absolute())
