"""Use signed immutable clients with the split-segment build of the paired loader."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

import iphoneos
import runpath
from paired_import import (CASES, KERNEL, MATRIX, build_root, check_boot,
                           digest, need, package, run_profiles)
from phone_pair import reports

LINE = 'LAYOUT XNU __TEXT r-x __DATA_CONST r-- __DATA rw- __LINKEDIT r--'
LABELS = ('swift', 'original', 'replacement')


def checked(text, label, plan=None):
    if label != 'swift':
        need('LAYOUT XNU' not in text and 'CHAIN offset64' not in text, 'Classic image treated as split')
        return runpath.check(text, label)
    check_boot(text, 'baseline')
    rows = [re.sub(r'^fork: child [0-9]+ ', 'fork: child ', s) for s in text.replace('\r','').splitlines()
            if s.startswith(('ARCH ', 'fork: ', 'LAYOUT ', 'CHAIN '))]
    expected = ['ARCH witness', LINE]
    if plan:
        expected.append(plan)
    expected += [f'fork: child ran it and exited with {128 if plan else 127}', 'ARCH finished']
    need(rows == expected
         and 'PASS macOS Swift' not in text, rows)
    if plan:
        return 'XNU r-x/r--/rw-/r-- offset64-checked libSystem-unsupported=128'
    return 'XNU r-x/r--/rw-/r-- chained-fixups-unsupported=127'


def plan_for(work):
    if work.name.startswith('paired-import-chains'):
        from chain_reference import reference
        return reference(work.parent/'paired-import-iphoneos.stage/fixture')['line']
    return None


def inputs(lab, work, label):
    diag = work.parent/'paired-import-iphoneos.stage'
    prior = work.parent/'paired-import-rpath'
    files, _ = iphoneos.inputs(lab, diag)
    dyld = work/'constant/dyld'
    subprocess.run(['/usr/bin/codesign','--verify','--strict',dyld],check=True)
    cmd = subprocess.check_output([lab/'bin/llvm-otool','-l',dyld],text=True)
    need([int(x,16) for x in re.findall(r'initprot (0x\w+)',cmd)] == [5,3,1]
         and 'LC_LOAD_DYLIB' not in cmd, 'Interpreter protections or dependencies')
    libs = {'dyld':dyld}
    if label == 'swift':
        saved = json.loads((diag/'inspection.json').read_bytes())
        files = {k:files[k] for k in ('witness',iphoneos.LIB)}
        for name, file in files.items():
            need(digest(file)==saved['images'][name]['sha256'], 'Changed Swift input')
        return ('witness',), files, libs
    programs = runpath.PROGRAMS
    old = work.parent/'paired-import/fixtures'
    for name in runpath.CLIENTS:
        files[name] = prior/'runpath'/name
    libs['libBolt.dylib'] = old/f'value{CASES[label][0]}.dylib'
    if label == 'original':
        files[iphoneos.LIB] = prior/'runpath'/iphoneos.LIB
    else:
        del files[iphoneos.LIB]
        libs['libStage.dylib'] = old/'wrong_kind'
    del files['witness']
    return programs, files, libs


def run(lab, work, label):
    need(work.parent == lab/'storage-lab/pac-kernel' and work.name.startswith(('paired-import-const.stage','paired-import-chains.stage'))
         and label in LABELS and not (work/label).exists(), 'Fresh stage')
    programs, files, libs = inputs(lab,work,label)
    def copy(folder, call):
        for name, src in files.items():
            shutil.copy2(src,folder/name)
            (folder/name).chmod(0o755)
    root = build_root(lab,work/label,programs,copy,libraries=libs,helpers=set(files)-set(programs))
    efi = package(lab,work/label,'baseline',root)
    kernel = work/label/'baseline/bolt.macho'
    need(digest(kernel)==KERNEL and efi.read_bytes().count(kernel.read_bytes())==1 and
         efi.read_bytes().count(root.read_bytes())==1, 'Package identity')
    plan = plan_for(work)
    rows = run_profiles(lab,efi,work,label,MATRIX['baseline'],lambda text:checked(text,label,plan),seconds=100)
    with (work/(label+'.summary')).open('x') as f:
        f.write('\n'.join(rows)+'\n')



def verify(lab, work):
    results = []
    plan = plan_for(work)
    for label in LABELS:
        _, files, libs = inputs(lab, work, label)
        path = work/label/'baseline'
        root = (path/'root.img').read_bytes()
        standalone = path/'standalone'
        payload = (standalone/'ram.bin').read_bytes()
        kernel = path/'bolt.macho'
        need(digest(kernel)==KERNEL and payload.count(kernel.read_bytes())==1 and
             payload.count(root)==1, 'Shared kernel and root')
        for src in (*files.values(), *libs.values()):
            need(root.count(src.read_bytes())==1, 'Packaged image '+str(src))
        if label == 'replacement':
            for file in ('paired-import-rpath/runpath/', 'paired-import-iphoneos.stage/fixture/'):
                need((work.parent/file/iphoneos.LIB).read_bytes() not in root, 'Unexpected sibling')
        rows = (work/(label+'.summary')).read_text().splitlines()
        efi = standalone/'qemu/EFI/BOOT/BOOTAA64.EFI'
        for phone,cpu,log,text,outcome in reports(efi,work,label,MATRIX['baseline'],rows):
            need(checked(text,label,plan)==outcome,'Changed outcome')
            if label == 'swift':
                # Transcript controls only. Never modify a guest image.
                bad = [text.replace('__DATA_CONST r--','__DATA_CONST '+a) for a in ('rw-', 'r-x', '---')]
                if plan:
                    bad.extend([text.replace(plan, ''), text.replace(plan, plan+'0'),
                                text.replace('exited with 128', 'exited with 127')])
                for altered in bad:
                    try:
                        checked(altered,label,plan)
                    except ValueError:
                        continue
                    raise ValueError('Accepted incorrect protection or fixup evidence')
            results.append(dict(case=label,profile=phone.name,cpu=cpu,sha256=digest(log),
                                root=digest(path/'root.img'),result=outcome))
    need(len(results)==12,'Incomplete profile coverage')
    return results


if __name__ == '__main__':
    os.umask(0o077)
    lab, directory = (Path(x).resolve() for x in sys.argv[1:3])
    if sys.argv[3] == '--verify':
        print(json.dumps(verify(lab,directory),indent=1))
    else:
        run(lab,directory,sys.argv[3])
