"""Local checks only. Default to both profiles. No downloads, flashing, or device access."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tarfile
import tempfile
import tomllib

ROOT = Path(__file__).resolve().parents[1]
NAME = 'apollo-source-2026-12-13'
ARCHIVE = ROOT / 'docs' / (NAME + '.tar.gz')
PIN = '7a97c531e46c3acd771eea5c3b9b89527b3e44fe353d55abfc38579343b35ca5'
SOURCE = ROOT / '.local' / NAME
DEVICE = SOURCE / 'UniXNU-apollo-ios27'
CORE = SOURCE / 'UniXNU'


def checked(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def sources():
    checked(digest(ARCHIVE) == PIN, 'Unexpected archive hash')
    if not SOURCE.exists():
        SOURCE.parent.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=SOURCE.parent) as tmp:
            with tarfile.open(ARCHIVE) as tar:
                tar.extractall(tmp, filter='data')
            (Path(tmp) / NAME).rename(SOURCE)
    manifest = json.loads((SOURCE / 'source-manifest.json').read_text())
    for filename, sha in manifest['files'].items():
        checked(digest(SOURCE / filename) == sha, 'Reference changed: ' + filename)
    print(f"Verified {len(manifest['files'])} source files", flush=True)


def run(*args, **kw):
    subprocess.run(args, check=True, **kw)


def abi(tmp):
    # Compile against the exact exported header without the full firmware SDK.
    (tmp / 'Base.h').write_text('''#include <stdint.h>
#include <stddef.h>
typedef uint16_t UINT16;
typedef uint32_t UINT32;
typedef uint64_t UINT64;
typedef char CHAR8;
#define OFFSET_OF offsetof
#define STATIC_ASSERT _Static_assert
''')
    driver = CORE / 'drivers/DarwinBoot/DarwinBootPkg/Driver'
    run('clang', '-target', 'arm64-apple-darwin', '-ffreestanding', '-std=c11',
        '-Werror', '-I', tmp, '-I', driver, '-fsyntax-only', '-x', 'c', '-',
        input=b'''#include "BootArgs.h"
_Static_assert(sizeof(((DARWIN_BOOT_ARGS*)0)->CommandLine)==1024,"line size");
_Static_assert(offsetof(DARWIN_BOOT_ARGS,BootFlags)==1136,"boot flags");
_Static_assert(offsetof(DARWIN_BOOT_ARGS,MemorySizeActual)==1144,"memory");
_Static_assert(sizeof(DARWIN_BOOT_ARGS)==1152,"size");
''')
    for stub in ('Uefi.h','Library/BaseMemoryLib.h','Protocol/GraphicsOutput.h'):
        (tmp/stub).parent.mkdir(exist_ok=True)
        (tmp/stub).touch()
    run('clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
        '-I',tmp,'-I',driver,ROOT/'tools/video.c','-o',tmp/'video')
    print('DarwinBoot ARM64 layout passed (1152 bytes, 1024-byte command line)',flush=True)


def decode(blob):
    """Independent reader for the generated Apple tree. No outputs saved to disk."""
    pos, nodes = 0, {}
    def take(n):
        nonlocal pos
        checked(0 <= n <= len(blob)-pos, 'truncated tree')
        pos += n
        return blob[pos-n:pos]
    def visit(parent, depth):
        count, children = struct.unpack('<II', take(8))
        checked(depth < 32 and count > 0, 'invalid node')
        fields = {}
        for _ in range(count):
            key, size = struct.unpack('<32sI', take(36))
            key = key.rstrip(b'\0').decode()
            checked(key not in fields, 'duplicate property ' + key)
            fields[key] = take(size)
            take(-size % 4)
        label = fields['name'].rstrip(b'\0').decode()
        path = parent + '/' + label if depth else ''
        checked(path not in nodes, 'duplicate node')
        nodes[path] = fields
        for _ in range(children):
            visit(path, depth+1)
    visit('', 0)
    checked(pos == len(blob), 'trailing bytes')
    return nodes


def config(path):
    return tomllib.loads(path.read_text())


def profile(name, tmp):
    from unixnu.devicetree import generate
    from unixnu.profiles import merge
    folder = ROOT / 'devices' / name
    device = config(folder / 'profile.toml')
    checked(device['device'] == name, 'profile swapped')
    dtb = tmp / (name+'.dtb')
    args = ['dtc','-I','dts','-O','dtb','-o',dtb]
    if name == 'apollo':
        board = config(SOURCE / device['board'])
        os_profile = config(DEVICE / 'os-profiles' / device['os'] / 'profile.toml')
        checked(board['board']['name']==name and board['board']['soc']==device['soc']
                and board['board']['os_profile']==device['os']
                and os_profile['os']['xnu_version']==device['xnu'], 'wrong Apollo board/OS')
        run(*args,'-i',SOURCE / device['includes'],SOURCE / device['dts'])
        # Temporary host-only seed. No real device identifiers or payloads.
        raw = generate(dtb, merge(os_profile, board), unique_chip_id='1', data=True)
        expected = device['reference_dram_bytes']
    else:
        run(*args, ROOT / device['dts'])
        raw = generate(dtb, {})
        expected = device['fixture_bytes']
    nodes = decode(raw)
    w,h = device['display']
    if name == 'apollo':
        # Exercise a padded stride without assigning an actual Apollo framebuffer.
        stride = device['stride_pixels']
        video = [w,h,stride,1,0x10000000,stride*4*h]
    else:
        measured = json.loads((folder/'razer-native.json').read_text())['gop']
        video = [w,h,measured['stride_pixels'],measured['format'],measured['base'],measured['bytes']]
    run(tmp/'video',*map(str,video),env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
    checked(device['compatible'].encode() in nodes['']['compatible'].split(b'\0'), 'board identity')
    chosen = nodes['/chosen']
    checked(struct.unpack('<Q',chosen['dram-size'])[0] == expected, 'DRAM mismatch')
    if name == 'apollo':
        checked(struct.unpack('<Q',chosen['darwinboot-memory-size'])[0] ==
                device['reference_owned_bytes'], 'Apollo window')
        checked('PackedRAMDisk' in nodes['/chosen/memory-map'], 'packed disk missing')
    else:
        checked('darwinboot-memory-size' not in chosen and 'unique-chip-id' not in chosen, 'Apollo settings in Bolt')
        gop = json.loads((folder / 'razer-native.json').read_text())['gop']
        checked(device['display']==[gop['width'],gop['height']] and
                device['stride_pixels']==gop['stride_pixels'] and device['gop_format']==gop['format'], 'Bolt GOP mismatch')
    for i in range(8):
        cpu = nodes['/cpus/cpu'+str(i)]
        checked(struct.unpack('<I',cpu['reg'])==(i*256,), 'CPU affinity')
        checked(struct.unpack('<I',cpu['timebase-frequency'])==(19200000,), 'timebase')
    checked(nodes['/psci']['method']==b'smc\0', 'PSCI')
    child,base,span = struct.unpack('<3Q',nodes['/arm-io']['ranges'])
    d,ds,r,rs = struct.unpack('<4Q',nodes['/arm-io/intc']['reg'])
    checked(child==0 and max(d+ds,r+rs)<=span and (d+base,ds,r+base,rs)==
            (0x17a00000,65536,0x17a60000,1048576),'GIC address translation')
    print(f"{name}: {device['role']}, {len(raw)} ADT bytes, CPU/clock/PSCI/GIC/memory/video passed",flush=True)


def regressions(tmp):
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0')
    run(sys.executable,SOURCE/'GopFramebuffer-apollo/Test/check-gpu-fallback.py',env=env)
    run(sys.executable,SOURCE/'GopFramebuffer-apollo/Test/check-fence-wait.py',env=env)
    run(sys.executable,CORE/'scripts/check-render-server-recovery-host.py',env=env)
    touch = DEVICE / 'package/touch'
    run('clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
        '-I',CORE/'drivers/QcomGeniSpi',touch/'ApolloTouchWire.c',touch/'test-wire.c','-o',tmp/'touch')
    # Nonfunctional synthetic input for the mock SPI transport. Never sent to hardware.
    fixture = bytearray(0x22000)
    for i, (offset, address, size) in enumerate([(256,0,80960),(98560,160064,17272)]):
        struct.pack_into('<III',fixture,i*12,offset,address,size-1)
        fixture[offset:offset+size] = bytes((j*17+i)%251 for j in range(size))
    fixture[0x1f001] = 255
    fixture[0x1fffd:0x20000] = b'NVT'
    (tmp/'synthetic').write_bytes(fixture)
    run(tmp/'touch',tmp/'synthetic',env=env)
    print('Apollo simulated SPI, touch decoder and reports passed with synthetic data')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target',choices=['apollo','bolt','both'],nargs='?',default='both')
    parser.add_argument('--fresh',action='store_true',
                        help='Verify and use a temporary extraction of the pinned source archive')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        if args.fresh:
            SOURCE = tmp / NAME
            DEVICE = SOURCE / 'UniXNU-apollo-ios27'
            CORE = SOURCE / 'UniXNU'
        sources()
        sys.path.insert(0,str(CORE/'scripts'))
        abi(tmp)
        for name in (['apollo','bolt'] if args.target=='both' else [args.target]):
            profile(name,tmp)
        if args.target!='bolt':
            regressions(tmp)
