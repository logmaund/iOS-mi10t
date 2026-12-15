"""Exercise the archived ARM64 loader with one locally compiled iOS import."""
from pathlib import Path
import json
import os
import re
import shutil
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'services'))
from test_services import MATRIX, build_root, check_boot, digest, need, package, run_profiles
from phone_pair import check_profile, targets

LOADER = 'b6b011204a1c7abf5a1ee23fcd60303b28770880290ee3ea00cc19911beeda9a'
KERNEL = '9c12c660b9c19124502cc2e7c5fdcf2a64b1e05641d8d7e0d143408cd14bda19'
PROGRAMS = ('client', 'unrelated', 'staged')
CASES = {'original': (5, 111), 'replacement': (11, 114)}


def inspect(lab, folder):
    """Verify signatures, platform, load commands, protections and non-lazy bind."""
    def show(*args):
        return subprocess.check_output(args, text=True)
    records = {}
    for name in (*PROGRAMS, 'wrong_kind', 'value5.dylib', 'value11.dylib', 'other.dylib', 'stage.dylib'):
        path = folder/name
        need(path.is_file() and not path.is_symlink(), name)
        subprocess.run(['/usr/bin/codesign', '--verify', '--strict', path], check=True)
        library = name.endswith('.dylib')
        header = struct.unpack('<5I', path.read_bytes()[:20])
        need(header[:4] == (0xfeedfacf, 0x100000c, 0, 6 if library else 2), 'ARM64 file kind')
        commands = show(lab/'bin/llvm-otool', '-l', path)
        need(re.search(r'platform\s+2\b', commands) and 'LC_CODE_SIGNATURE' in commands, 'iOS image')
        prot = [int(v, 16) for v in re.findall(r'initprot (0x\w+)', commands)]
        need(prot == ([5, 1] if library else [0, 5, 3, 1] if name in PROGRAMS else [0, 5, 1]),
             (name, 'segment protections', prot))
        lib = 'libStage' if name in ('staged', 'stage.dylib') else 'libBolt'
        symbol = '_alternate_value' if name in ('unrelated', 'other.dylib') else '_sample_value'
        info = show(lab/'bin/llvm-objdump', '--macho', '--dylibs-used', '--exports-trie' if library else '--bind', path)
        if name != 'wrong_kind':
            need(re.findall(r'^\s*(/usr/lib/\S+\.dylib) ', info, re.M) == ['/usr/lib/'+lib+'.dylib'],
                 (name, 'dependency identity', info))
            if library:
                need(re.findall(r'^0x\w+\s+(\S+)', info, re.M) == [symbol], 'Single export')
            else:
                rows = [r.split() for r in info.splitlines() if r.startswith('__')]
                need(rows == [['__DATA','__data','0x100008000','pointer','0',lib,symbol]], (name,rows))
        records[name] = dict(sha256=digest(path), protections=prot, commands=info.splitlines()[1:])
    return records


def check(text, label):
    check_boot(text, 'baseline')
    bias, missing = CASES[label]
    statuses = (3*(11+3) + 2*bias, 117, missing)
    expected = []
    for program, status in zip(PROGRAMS, statuses):
        expected.extend(['ARCH '+program, f'fork: child ran it and exited with {status}'])
    observed = [re.sub(r'^fork: child [0-9]+ ', 'fork: child ', line) for line in
                text.replace('\r','').splitlines() if line.startswith(('ARCH ', 'fork: '))]
    need(observed == expected + ['ARCH finished'], (label, observed))
    return 'client=%d unrelated=%d staged=%d' % statuses


def run(lab, work):
    need(work.parent == lab/'storage-lab/pac-kernel' and work.name.startswith('paired-import.stage'),
         'Fresh separate stage required')
    need(not any((work/label).exists() for label in CASES), 'Occupied stage')
    fixtures = work/'fixtures'
    if not fixtures.exists():
        subprocess.run(['bash','build.sh',lab,fixtures], check=True, cwd=HERE)
    records = inspect(lab, fixtures)
    with (work/'fixtures.json').open('x') as f:
        json.dump(records, f, indent=1)
    archive = lab/'known-good/usb-log-test11'
    subprocess.run(['shasum','-a','256','-c','SHA256SUMS'], cwd=archive, check=True)
    loader = archive/'payload/dyld'
    kernel = archive/'payload/bolt.macho'
    need(digest(loader) == LOADER and digest(kernel) == KERNEL, 'Unexpected input')
    need(digest(archive/'source/multi/linker.c') ==
         '67c0b354a1eb6b0b5eebced10937dec02b6f8cbb249d8c7bb2e16772e65e4e5b', 'Review loader source')

    def programs(bindir, call):
        for name in PROGRAMS:
            shutil.copy2(fixtures/name, bindir/name)
            (bindir/name).chmod(0o755)

    results = []
    for label, (bias, _) in CASES.items():
        stage = work/label
        libs = {'dyld': loader, 'libBolt.dylib': fixtures/f'value{bias}.dylib'}
        if label == 'replacement':
            libs['libStage.dylib'] = fixtures/'wrong_kind'
        root = build_root(lab, stage, PROGRAMS, programs, libraries=libs)
        efi = package(lab, stage, 'baseline', root)
        image = efi.read_bytes()
        need(image.count(kernel.read_bytes()) == image.count(root.read_bytes()) == 1, 'Kernel and root')
        results.append(f'{label} root {digest(root)} EFI {digest(efi)}')
        results.extend(run_profiles(lab, efi, work, label, MATRIX['baseline'], lambda t: check(t, label)))
    need(inspect(lab, fixtures) == records, 'Fixtures changed')
    with (work/'summary.log').open('x') as f:
        f.write('\n'.join(results)+'\n')
    verify(lab, work)


def verify(lab, work):
    need(inspect(lab, work/'fixtures') == json.loads((work/'fixtures.json').read_text()), 'Input drift')
    fixtures = work/'fixtures'
    summary = (work/'summary.log').read_text().splitlines()
    for label, (bias, _) in CASES.items():
        base = work/label/'baseline'
        image = base/'root.img'
        root = image.read_bytes()
        need(digest(base/'bolt.macho') == KERNEL and
             digest(work/label/'vm/fixtures/usr/lib/dyld') == LOADER, 'Archived inputs')
        for file in [work/label/'vm/fixtures/usr/lib/dyld', fixtures/f'value{bias}.dylib',
                     *(fixtures/name for name in PROGRAMS)]:
            need(root.count(file.read_bytes()) == 1, 'Root contents ' + file.name)
        for file in ['other.dylib','stage.dylib', 'value11.dylib' if bias == 5 else 'value5.dylib']:
            need((fixtures/file).read_bytes() not in root, 'Unexpected alternate provider')
        need(root.count((fixtures/'wrong_kind').read_bytes()) == int(label == 'replacement'),
             'Wrong-kind control')
        payload = (base/'standalone/ram.bin').read_bytes()
        need(payload.count(root) == payload.count((base/'bolt.macho').read_bytes()) == 1,
             'Unexpected shared payload')
        efi = base/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        need(f'{label} root {digest(image)} EFI {digest(efi)}' in summary, 'Package digest')
        for phone, cpu in targets(MATRIX['baseline']):
            virtual = work/'profiles'/label/phone.name/'virtual.efi'
            need(virtual.read_bytes().count(payload) == 1 and
                 f'{label} {phone.name} EFI SHA-256 {digest(virtual)}' in summary, 'Profile image')
            text = (work/f'{label}-{phone.name}-{cpu}.log').read_text()
            memory = check_profile(text, phone)
            result = check(text, label)
            need(f'PASS {label} {phone.name} {cpu} {result} RAM {memory} MiB' in summary,
                 'Profile result')
            try:
                check(text, 'replacement' if label == 'original' else 'original')
            except ValueError:
                pass
            else:
                raise ValueError('Wrong library transcript accepted')
    print('PASS two ARM64 cases, eight paired boots, cross-case transcripts rejected')


if __name__ == '__main__':
    os.umask(0o077)
    (verify if sys.argv[1:] and sys.argv[1] == '--verify' else run)(
        Path(sys.argv[-2]).resolve(), Path(sys.argv[-1]).resolve())
