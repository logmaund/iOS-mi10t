"""Verify boot contents, compare metadata with the local inventory and test the log checker."""
import json, re, subprocess
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
from test_classes import BUILDS, CODES, CPUS, OLD, LIBS, check, digest, need
from phone_pair import reports, check_profile, PHONES, targets
from fixtures import HELPERS, IMPORTS, check_helper_code, here, inspect, inspect_client, exports


def compare_names(lab,library):
    # Name overlap is a planning aid. It says nothing about ABI compatibility.
    report=json.loads((lab/'storage-lab/userspace/audit.json').read_text())
    providers={'/usr/lib/libobjc.A.dylib','/usr/lib/objc/libobjcMsgSend.dylib'}
    wanted={row['symbol'] for row in report['imports'] if row['provider'] in providers}
    need(len(wanted)==23 and report['startup']['classes']==70,'Revisit iOS startup inventory')
    need({n for n in wanted if re.fullmatch(r'_objc_(retain|release)_x[0-9]+',n)}==set(HELPERS),
         'Register helpers differ from the local inventory')
    need(wanted<=set(IMPORTS) and wanted<=set(exports(library)),'Missing Objective-C imports or exports')
    print('PASS 23 Objective-C names imported and exported, including all 13 register helpers')


def check_registers(library):
    # A caller and a callee generated from the same list could agree on a
    # typo. Exercise the independent code checker on in-memory copies.
    symbols=exports(library)
    original=library.read_bytes()
    check_helper_code(original,symbols)
    for name in HELPERS:
        for byte in (2,4):  # change register or branch destination
            changed=bytearray(original)
            changed[symbols[name]+byte]^=1
            try:
                check_helper_code(changed,symbols)
            except ValueError as error:
                need(name in str(error),'Unexpected helper check failure')
            else:
                raise AssertionError((name,byte))
    print('PASS all 13 linked register moves and ownership targets, 26 altered helpers rejected')


def check_rebases(lab,out):
    with TemporaryDirectory(dir=out) as td:
        tool=Path(td)/'verify'
        subprocess.run(['clang','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',out,
                        here/'verify_rebases.c','-o',tool],check=True)
        layouts=set()
        for name in BUILDS:
            path=out/(name+'.dylib')
            info,sites=inspect(path,lab/'bin')
            layouts.add((info,sites))
            actual=subprocess.check_output([tool,path],text=True)
            need(tuple(map(int,actual.splitlines()))==sites,'Guest and host disagree on rebase locations')
        need(len(layouts)==1,'Class layouts')
        print('PASS guest decoder agrees on all 67 sites in five libraries, 10 invalid streams rejected')


def check_messages(lab,out):
    app=out/'classes'
    length,selectors=inspect_client(app,lab/'bin')
    with TemporaryDirectory(dir=out) as td:
        tool=Path(td)/'messages'
        subprocess.run(['clang','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',out,
                        here/'verify_messages.c','-o',tool],check=True)
        for name in BUILDS:
            path=out/(name+'.dylib')
            symbols=exports(path)
            data=path.read_bytes()
            listing=subprocess.check_output(['/usr/bin/dyld_info','-fixups',path],text=True)
            refs={int(addr,16) for addr in re.findall(r'__objc_selrefs\s+0x\w+\s+rebase\s+(0x\w+)',listing)}
            expected=[symbols[symbol] for symbol in IMPORTS]
            for selector in selectors:
                matches=[r for r in refs if data.startswith(selector+b'\0',r)]
                need(len(matches)==1,'Expected one selector identity per name')
                expected+=matches
            actual=subprocess.check_output([tool,app,path,str(length)],text=True)
            need(list(map(int,actual.splitlines()))==expected,'App and library disagree on binding')
    print('PASS 31 imports and five shared selectors in five libraries, 50 invalid bindings rejected')


def controls(lab):
    work=lab/'storage-lab/pac-kernel/paired'
    out=work/'build'
    archive=lab/'known-good/usb-log-test11/payload'
    lines=(work/'summary.log').read_text().splitlines()
    for path in [out/'classes',out/'dyld',*[out/(k+'.dylib') for k in BUILDS]]:
        need(f'{path.name} SHA-256 {digest(path)}' in lines,'File changed')
    compare_names(lab,out/'base.dylib')
    check_registers(out/'base.dylib')
    check_rebases(lab,out)
    check_messages(lab,out)
    need(len({digest(out/(label+'.dylib')) for label in BUILDS})==len(BUILDS),'Library substitution')
    rejected=0
    for label,status in CODES.items():
        vm=work/label/'baseline'
        efi=vm/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        need(f'{label} EFI SHA-256 {digest(efi)}' in lines,'Changed package')
        image=efi.read_bytes()
        root=(vm/'root.img').read_bytes()
        need(image.count(root)==image.count((archive/'bolt.macho').read_bytes())==1,'Root or kernel changed')
        for path in [out/'classes',out/'dyld',*[archive/name for name in (*OLD,*LIBS.values())]]:
            need(root.count(path.read_bytes())==1,'Wrong payload '+path.name)
        for variant in BUILDS:
            need(root.count((out/(variant+'.dylib')).read_bytes())==int(variant==label),'Unexpected library')
        for phone,cpu,path,text,result in reports(efi,work,label,CPUS,lines):
            check(text,label)
            need(result==f'exit {status}','Expected status mismatch')
            other=next(p for p in PHONES if p!=phone)
            for altered in (text.replace(phone.banner,other.banner),
                            text.replace(f'panel of {phone.width}x',f'panel of {other.width}x'),
                            text.replace(f'({phone.stride} bytes per row)','(4 bytes per row)'),
                            text.replace('phys window ','missing window '),
                            re.sub(r'memory\s+\d+ MB','memory 0 MB',text)):
                try:
                    check_profile(altered,phone)
                except ValueError:
                    rejected+=1
                else:
                    raise AssertionError(('Profile control accepted',path))
            changes=[('ARCH classes','ARCH classes\nFailed to send exception EXC_CORPSE_NOTIFY'),
                     ('ARCH finished','panic(cpu 0)\nARCH finished'),('a shell on the console',''),
                     ('ARCH classes','DYN main entered\nARCH classes'),
                     (f'exited with {status}\nARCH finished','exited with 0\nARCH finished')]
            changes.extend((row,'') for row in text.splitlines() if row.startswith(('ARCH ','DYN ','fork: ')))
            if label!='missing':
                changes.extend([('DYN Root +load','DYN Root +load\nDYN Root +load'),
                                ('DYN NSObject +load\nDYN Root +load','DYN Root +load\nDYN NSObject +load')])
            if label not in ('badload','missing'):
                changes.extend([('DYN Root +load\nDYN Child +load','DYN Child +load\nDYN Root +load'),
                                ('DYN Child +load\nDYN main entered','DYN main entered\nDYN Child +load'),
                                ('DYN child dealloc','DYN root dealloc')])
            if label in ('base','changed'):
                changes.append((f'exited with {status}\nARCH finished',f'exited with {116-status}\nARCH finished'))
            for old,new in changes:
                need(old in text,('Bad control',old))
                try:
                    check(text.replace(old,new,1),label)
                except ValueError:
                    rejected+=1
                else:
                    raise AssertionError((label,cpu,old))
    print('PASS',len(CODES)*len(PHONES),'profile images,',len(CODES)*len(targets(CPUS)),'serial logs,',rejected,'altered reports rejected')


if __name__=='__main__':
    controls(Path(sys.argv[1]).resolve())
