"""Run the original two-module Swift fixture as an ordinary guest executable."""
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

import runpath
from paired_import import (KERNEL, MATRIX, build_root, check_boot, check_profile, digest,
                           need, package, run_profiles, targets)

HERE = Path(__file__).resolve().parent
LIB = runpath.LIB
DYLD = '77a448e67d980ab6b6ad06f59daa8e7debe765aebf735acf8f05ea7dbc0b8300'
CASES = {'client': 52, 'unrelated': 117, 'staged': 111, 'witness': 109}
LABEL = 'iphoneos'


def checked(text):
    check_boot(text, 'baseline')
    expected = []
    for program, code in CASES.items():
        expected += ['ARCH '+program, 'fork: child ran it and exited with '+str(code)]
    got = [re.sub(r'^fork: child [0-9]+ ', 'fork: child ', line)
           for line in text.replace('\r', '').splitlines() if line.startswith(('ARCH ', 'fork: '))]
    need(got == expected + ['ARCH finished'] and 'PASS macOS Swift' not in text, got)
    return 'C=52,117,111 Swift-image-rejected=109'


def inputs(lab, work):
    prior = work.parent/'paired-import-rpath'
    runpath.verify(lab, prior)
    loader = prior/'runpath/dyld'
    need(digest(loader) == DYLD, 'Review loader')
    files = {k: work.parent/'paired-import/fixtures'/k for k in runpath.old.PROGRAMS}
    for name, kind in (('witness', 2), (LIB, 6)):
        path = work/'fixture'/name
        need(path.resolve() == path and path.is_file(), name)
        subprocess.run(['/usr/bin/codesign', '--verify', '--strict', path], check=True)
        need(struct.unpack_from('<4I', path.read_bytes()) == (0xfeedfacf, 0x100000c, 0, kind),
             'Expected ARM64 '+name)
        need(re.search(r'platform\s+2\b', subprocess.check_output(
            [lab/'bin/llvm-otool', '-l', path], text=True)), 'Expected iOS')
        files[name] = path
    return files, {'dyld': loader, 'libBolt.dylib': work.parent/'paired-import/fixtures/value5.dylib'}


def run(lab, work):
    need(work.parent == lab/'storage-lab/pac-kernel' and work.name.startswith('paired-import-iphoneos.stage')
         and not any((work/x).exists() for x in (LABEL, 'profiles', 'summary.log')), 'Fresh stage')
    files, libs = inputs(lab, work)

    def programs(bindir, call):
        for name, source in files.items():
            shutil.copy2(source, bindir/name)
            (bindir/name).chmod(0o755)

    root = build_root(lab, work/LABEL, tuple(CASES), programs, libraries=libs, helpers=[LIB])
    efi = package(lab, work/LABEL, 'baseline', root)
    kernel = work/LABEL/'baseline/bolt.macho'
    need(digest(kernel) == KERNEL and efi.read_bytes().count(kernel.read_bytes()) == 1
         and efi.read_bytes().count(root.read_bytes()) == 1, 'Kernel or RAM root')
    rows = run_profiles(lab, efi, work, LABEL, MATRIX['baseline'], checked, seconds=100)
    with (work/'summary.log').open('x') as stream:
        stream.write('\n'.join(rows)+'\n')


if __name__ == '__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
