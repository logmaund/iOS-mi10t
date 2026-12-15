"""Correlate paired status 109 with the first mismatching Mach-O command."""
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

import iphoneos as test
from paired_import import MATRIX, check_profile, digest, need, targets
from swift_dependency_audit import CORE, read_source

SYSTEM = '/usr/lib/libSystem.B.dylib'
LINKER = test.HERE/'../../usb-log/multi/linker.c'


def prefix(path):
    # Static comparison against the pinned parser. No guest instrumentation.
    # This is the historical status-109 audit. Its guest interpreter remains
    # pinned to b84ffef, even when a different parser is checked out.
    source = subprocess.check_output(['git', 'show',
        'b84ffefa617fe9edbd6a0b6955f5e001b6442bef:devices/bolt/xnu/usb-log/multi/linker.c'],
        cwd=test.HERE)
    need(hashlib.sha256(source).hexdigest() == '52fbd7c199c71bcf115d2ab84ec6c6b7ddc6147d1a4fc77afdb7246aed3048e9',
         'Recheck parser ordering')
    data = path.read_bytes()
    magic, arch, subtype, kind, count, size = struct.unpack_from('<6I', data)
    need((magic, arch, subtype, kind) == (0xfeedfacf, 0x100000c, 0, 2)
         and 3 <= count <= 32 and size <= 16384-32, 'Earlier header stop')
    pos = 32
    segments = []
    for i in range(3):
        cmd, length, name, address, extent, offset, stored, _, prot = struct.unpack_from(
            '<II16s4QII', data, pos)
        need(cmd == 0x19 and length >= 72 and not length % 8 and pos+length <= 32+size,
             'Earlier command stop')
        segments.append([name.rstrip(b'\0').decode(), address, extent, offset, stored, prot])
        pos += length
    need(segments[:2] == [['__PAGEZERO', 0, 1<<32, 0, 0, 0],
                           ['__TEXT', 1<<32, 32768, 0, 32768, 5]], 'Check prefix again')
    return segments


def report(lab, work):
    files, libs = test.inputs(lab, work)
    control = prefix(files['client'])
    actual = prefix(files['witness'])
    need(control[2][0] == '__DATA' and actual[2][0] == '__DATA_CONST', 'Recheck first mismatch')
    cache = read_source(lab, {}, 'iPhoneOS Swift import audit').cache
    exports = set(subprocess.check_output([lab/'bin/llvm-nm', '--extern-only', '--defined-only',
                                          '-j', files[test.LIB]], text=True).splitlines())
    images = {}
    for name in ('witness', test.LIB):
        file = files[name]
        commands = subprocess.check_output([lab/'bin/llvm-otool', '-l', file], text=True)
        def paths(cmd):
            return re.findall(r'cmd LC_'+cmd+r'\s+cmdsize \d+\s+(?:name|path) (\S+)', commands)
        client = name == 'witness'
        edge = ['@rpath/'+test.LIB]
        need(paths('LOAD_DYLIB') == (edge if client else []) + [SYSTEM, CORE] and
             paths('ID_DYLIB') == ([] if client else edge) and
             paths('LOAD_DYLINKER') == (['/usr/lib/dyld'] if client else []) and
             'LC_DYLD_CHAINED_FIXUPS' in commands, 'Load commands')
        imports = subprocess.check_output(['/usr/bin/dyld_info','-imports',file], text=True)
        rows = re.findall(r'^\s*0x[\da-fA-F]+\s+(\S+)\s+\(from ([^)]+)\)', imports, re.M)
        need(len(rows) == sum(s.strip().startswith('0x') for s in imports.splitlines()), 'Imports')
        local = [s for s, lib in rows if lib == 'libWitnessContract']
        core = [s for s, lib in rows if lib == 'libswiftCore']
        need(set(local) <= exports and len(local) == (4 if client else 0)
             and len(core)+len(local) == len(rows), 'Unexpected bindings')
        need((len(core) == 11 and '_swift_getWitnessTable' in core) if client
             else core == ['_swift_conformsToProtocol'], 'Check Swift imports')
        routes = {s:cache.route(CORE,s,set()) for s in core}
        images[name] = dict(sha256=digest(file), size=file.stat().st_size, loads=paths('LOAD_DYLIB'),
                            identity=paths('ID_DYLIB'), rpaths=paths('RPATH'), contractImports=local,
                            swiftFileRoutes24A446=routes, chainedFixups=True,
                            platform=subprocess.check_output(['/usr/bin/dyld_info','-platform',file],
                                                             text=True).splitlines()[-1].split())
    baseline = work/test.LABEL/'baseline'
    root = (baseline/'root.img').read_bytes()
    payload = (baseline/'standalone/ram.bin').read_bytes()
    kernel = baseline/'bolt.macho'
    need(digest(kernel) == test.KERNEL and payload.count(kernel.read_bytes()) == payload.count(root) == 1,
         'Payload identity')
    for path in [*files.values(), *libs.values()]:
        need(root.count(path.read_bytes()) == 1, 'Packaged identity '+str(path))
    summary = (work/'summary.log').read_text().splitlines()
    boots = []
    for phone, cpu in targets(MATRIX['baseline']):
        image = work/'profiles'/test.LABEL/phone.name/'virtual.efi'
        need(image.read_bytes().count(payload) == 1 and
             f'iphoneos {phone.name} EFI SHA-256 {digest(image)}' in summary, 'Profile image')
        text = (work/f'iphoneos-{phone.name}-{cpu}.log').read_text()
        ram = check_profile(text, phone)
        outcome = test.checked(text)
        need(f'PASS iphoneos {phone.name} {cpu} {outcome} RAM {ram} MiB' in summary, 'Transcript')
        boots.append(dict(profile=phone.name,cpu=cpu,result=outcome,ramMiB=ram,efi=digest(image)))
    return dict(boots=boots, kernel=test.KERNEL, root=digest(baseline/'root.img'), loader=test.DYLD,
                swiftEntry=False, observed='109 (application parse rejected before load)',
                staticFirstMismatch='LC_SEGMENT_64 index 2, expected __DATA, found __DATA_CONST',
                controlPrefix=control, witnessPrefix=actual, images=images)


if __name__ == '__main__':
    lab, work = (Path(p).resolve() for p in sys.argv[1:])
    result = report(lab, work)
    print(result['observed'], result['staticFirstMismatch'])
    with (work/'inspection.json').open('x') as stream:
        json.dump(result, stream, indent=1)
