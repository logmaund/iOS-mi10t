"""Paired QEMU loader regression for the first dependency of WitnessClient."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

import paired_import as old
from paired_import import (MATRIX, build_root, check_boot, check_profile, digest,
                           need, package, run_profiles, targets)

HERE = Path(__file__).resolve().parent
LIB = 'libWitnessContract.dylib'
CLIENTS = ('sibling', 'no_path', 'other_path')
PROGRAMS = old.PROGRAMS + CLIENTS
PATH = '@executable_path'


def audit(lab, work):
    """Compare the actual host and guest load commands without executing cache code."""
    def meta(file):
        subprocess.run(['/usr/bin/codesign', '--verify', '--strict', file], check=True)
        listing = subprocess.check_output([lab/'bin/llvm-otool','-l',file],text=True)
        def names(command):
            return re.findall(r'cmd LC_'+command+r'\s+cmdsize \d+\s+(?:name|path) (\S+)', listing)
        return dict(sha256=digest(file), platform=int(re.search(r'platform\s+(\d+)',listing)[1]),
                    deps=names('LOAD_DYLIB'), rpaths=names('RPATH'), identity=names('ID_DYLIB'),
                    prot=[int(x,16) for x in re.findall(r'initprot (0x\w+)',listing)])
    host = work.parent/'apple-sb-runtime-audit'
    saved = json.loads((host/'manifest.json').read_text())
    need(saved['source'].startswith('2512eb6'), 'Unknown host fixture')
    for name in ('client',LIB):
        need(digest(host/name) == saved['required'][name]['sha256'], 'Host fixture changed')
    real, contract = meta(host/'client'), meta(host/LIB)
    edge = '@rpath/'+LIB
    need(real['platform'] == contract['platform'] == 1 and real['rpaths'] == [PATH] and
         real['deps'] == [edge,'/usr/lib/libSystem.B.dylib','/usr/lib/swift/libswiftCore.dylib']
         and contract['identity'] == [edge], 'Host load commands')
    output = subprocess.check_output([host/'client'],text=True).strip()
    need(output.startswith('PASS macOS Swift'), 'Host control failed')
    built = work/'runpath'
    need((built/'dyld').stat().st_mode & 0o100, 'Package an executable interpreter')
    rows = {name:meta(built/name) for name in (*CLIENTS,LIB,'dyld')}
    need(all(x['platform'] == 2 for x in rows.values()), 'Expected iOS target')
    need(rows[LIB]['identity'] == contract['identity'] and not rows[LIB]['deps'] and
         rows[LIB]['prot'] == [5,1], 'Sibling identity and layout')
    need(not rows['dyld']['deps'] and rows['dyld']['prot'] == [5,3,1], 'Interpreter protections')
    for name, paths in zip(CLIENTS, (real['rpaths'], [], [PATH+'/Frameworks'])):
        row = rows[name]
        need(row['deps'] == [real['deps'][0]] and row['rpaths'] == paths and row['prot'] == [0,5,3,1],
             'Runpath client '+name)
        info = subprocess.check_output([lab/'bin/llvm-objdump','--macho','--bind',built/name],text=True)
        need([r.split() for r in info.splitlines() if r.startswith('__')] ==
             [['__DATA','__data','0x100008000','pointer','0','libWitnessContract','_contract_transform']],
             'Unexpected fixture binding')
    return dict(mac=real, macLibrary=contract, macResult=output, guest=rows)


def check(text, label):
    check_boot(text, 'baseline')
    bias, wrong = old.CASES[label]
    statuses = (42+2*bias,117,wrong,42 if label == 'original' else 111,109,109)
    rows = []
    for name, status in zip(PROGRAMS, statuses):
        rows.extend(['ARCH '+name, f'fork: child ran it and exited with {status}'])
    got = [re.sub(r'^fork: child [0-9]+ ', 'fork: child ', line) for line in
           text.replace('\r','').splitlines() if line.startswith(('ARCH ','fork: '))]
    need(got == rows+['ARCH finished'], (label,got))
    return ' '.join(f'{name}={status}' for name,status in zip(PROGRAMS,statuses))


def run(lab, work):
    need(work.parent == lab/'storage-lab/pac-kernel' and work.name.startswith('paired-import-rpath.stage')
         and not any((work/x).exists() for x in old.CASES), 'Use separate staging')
    previous = work.parent/'paired-import'
    old.verify(lab,previous)
    built = work/'runpath'
    if not built.exists():
        subprocess.run(['bash','build_runpath.sh',lab,built],cwd=HERE,check=True)
    with (work/'bindings.json').open('x') as f:
        json.dump(audit(lab,work),f,indent=1)
    existing = previous/'fixtures'
    kernel = lab/'known-good/usb-log-test11/payload/bolt.macho'
    need(digest(kernel)==old.KERNEL,'Baseline kernel')
    summary=[]
    for label,(bias,_) in old.CASES.items():
        stage=work/label
        helpers=[LIB] if label=='original' else []
        def programs(bindir, call):
            for name in (*PROGRAMS,*helpers):
                source = existing if name in old.PROGRAMS else built
                shutil.copy2(source/name,bindir/name)
                (bindir/name).chmod(0o755)
        libs={'dyld':built/'dyld','libBolt.dylib':existing/f'value{bias}.dylib'}
        if label=='replacement':
            libs['libStage.dylib']=existing/'wrong_kind'
        root=build_root(lab,stage,PROGRAMS,programs,libraries=libs,helpers=helpers)
        efi=package(lab,stage,'baseline',root)
        need(efi.read_bytes().count(kernel.read_bytes())==1 and
             efi.read_bytes().count(root.read_bytes())==1,'Package identity')
        summary.append(f'{label} root {digest(root)} EFI {digest(efi)}')
        summary.extend(run_profiles(lab,efi,work,label,MATRIX['baseline'],lambda t:check(t,label)))
    with (work/'summary.log').open('x') as stream:
        stream.write('\n'.join(summary)+'\n')
    verify(lab,work)


def verify(lab,work):
    need(audit(lab,work)==json.loads((work/'bindings.json').read_text()),'Changed input')
    original = work.parent/'paired-import'
    old.verify(lab,original)
    summary=(work/'summary.log').read_text().splitlines()
    for label in old.CASES:
        base=work/label/'baseline'
        root=(base/'root.img').read_bytes()
        for name in old.PROGRAMS:
            need(root.count((original/'fixtures'/name).read_bytes())==1,'Prior client '+name)
        provider = original/'fixtures'/f'value{old.CASES[label][0]}.dylib'
        need(root.count(provider.read_bytes())==1,'Prior provider')
        sibling = work/label/'vm/fixtures/bin'/LIB
        need((sibling.is_file() and digest(sibling)==digest(work/'runpath'/LIB))
             if label=='original' else not sibling.exists(),'Sibling location')
        need(root.count((work/'runpath'/LIB).read_bytes())==int(label=='original'),'Sibling presence')
        need(root.count((work/'runpath/dyld').read_bytes())==1,'Wrong interpreter')
        for name in CLIENTS:
            need(root.count((work/'runpath'/name).read_bytes())==1,'Changed client')
        payload=(base/'standalone/ram.bin').read_bytes()
        need(digest(base/'bolt.macho')==old.KERNEL and payload.count(root)==1 and
             payload.count((base/'bolt.macho').read_bytes())==1,'Shared kernel and RAM disk')
        for phone,cpu in targets(MATRIX['baseline']):
            image=work/'profiles'/label/phone.name/'virtual.efi'
            need(image.read_bytes().count(payload)==1 and
                 f'{label} {phone.name} EFI SHA-256 {digest(image)}' in summary,'Profile identity')
            t=(work/f'{label}-{phone.name}-{cpu}.log').read_text()
            ram=check_profile(t,phone)
            outcome=check(t,label)
            need(f'PASS {label} {phone.name} {cpu} {outcome} RAM {ram} MiB' in summary,'Transcript')
    print('PASS eight runs, sibling import and three failure controls, all prior import cases')


if __name__=='__main__':
    os.umask(0o077)
    (verify if sys.argv[1]=='--verify' else run)(Path(sys.argv[-2]).resolve(),Path(sys.argv[-1]).resolve())
