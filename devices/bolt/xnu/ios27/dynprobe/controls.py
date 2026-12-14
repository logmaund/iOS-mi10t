"""Recheck the packaged files, matched logs and deliberate report failures."""
from pathlib import Path
import argparse
from test import CPUS, scenarios, paths, check, digest, kernel, need
from profiles import compare


def controls(lab,suite):
    work=lab/'storage-lab/pac-kernel'
    out,prefix=paths(work,suite)
    cases=scenarios(suite)
    summary=(out/'summary.log').read_text().splitlines()
    profiles=compare(out/'app')
    need(len(profiles)==212 and len(set(profiles[7:]))==205,'Profile count')
    need(sum(p[0]=='bind' for p in profiles)==10,'Bind count')
    providers=sorted({name for files,_,_ in cases.values() for name in files.values()})
    for name in ['app','dyld',*providers]:
        need(f'{name} SHA-256 {digest(out/name)}' in summary,'Fixture changed')
    if suite=='startup':
        from fixture import SYSTEM
        from startup import inspect, ALPHA, BETA
        for name,identity,dep in [('Alpha',ALPHA,None),('Beta',BETA,None),
                                  ('AlphaEdge',ALPHA,BETA),('BetaEdge',BETA,ALPHA),
                                  ('BadBeta',BETA,None)]:
            inspect(out/('lib'+name+'.dylib'),identity,dep,SYSTEM)
    if suite in ('objc','objects','pools','threads','tls','cleanup'):
        from fixture import SYSTEM
        from class_probe import inspect, VARIANTS, check_inventory
        check_inventory(lab)
        builds=VARIANTS[suite]
        layouts=[inspect(out/('Obj'+name+'.dylib'),lab/'bin',SYSTEM,suite)
                 for name,_,_ in builds]
        need(layouts.count(layouts[0])==len(layouts),'Changed class layout')
    if suite in ('tls','cleanup'):
        # Change only private copies of our own fixture. A failure elsewhere
        # (e.g. running a host tool) must not count as a rejected template.
        from tempfile import TemporaryDirectory
        original=(out/('Obj'+builds[0][0]+'.dylib')).read_bytes()
        offsets=(0x100a8,0x100b0,0x100b8,0x100b8+111)
        if suite=='cleanup':
            offsets=tuple(0x100a0+i*24+j for i in range(4) for j in (8,16))+(0x10100,0x10108)
        with TemporaryDirectory(dir=out) as directory:
            test_file=Path(directory)/'altered.dylib'
            for offset in offsets:
                changed=bytearray(original)
                changed[offset]^=1
                test_file.write_bytes(changed)
                try:
                    inspect(test_file,lab/'bin',SYSTEM,suite)
                except ValueError as error:
                    if str(error)!='TLS initial values': raise
                else:
                    raise AssertionError(('Accepted changed TLS initial values',offset))
        print('PASS',len(offsets),'changes to TLS descriptors and template rejected')
    rejected=0
    for label,(libraries,status,steps) in cases.items():
        package=work/(prefix+label)
        efi=package/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'
        need(f'{label} EFI SHA-256 {digest(efi)}' in summary,'Packaging changed')
        need(digest(package/'bolt.macho')==digest(work/'xnu'/kernel),'Different kernel')
        root=(package/'root.img').read_bytes()
        need(efi.read_bytes().count(root)==1,'Different embedded RAM disk')
        for name in ['app','dyld',*providers]:
            copies=int(name in ('app','dyld') or name in libraries.values())
            need(root.count((out/name).read_bytes())==copies,'Unexpected file on '+label+': '+name)
        for cpu in CPUS:
            # The serial console can emit CR CR LF. Normalize before multiline swaps.
            text=(out/(label+'-'+cpu+'.log')).read_bytes().decode(errors='replace').replace('\r','')
            need(check(text,label,suite)==status and f'PASS {label} {cpu} exit {status}' in summary,label)
            changes=[('ARCH finished',''),('a shell on the console',''),('DYN format 12 verified',''),
                     ('ARCH probe','panic(cpu 0)\nARCH probe'),('ARCH probe','a64emu: unexpected\nARCH probe'),
                     ('ROUNDTRIP-OK','ROUNDTRIP-FAIL'),('mismatches 0','mismatches 1'),
                     (' 0 skipped',' 1 skipped'),(f'exited with {status}','exited with 92')]
            if status<100:
                changes.extend([('DYN resolved','DYN unexpected'),('DYN 10 binds','DYN 9 binds')])
            else:
                changes.append(('ARCH finished','DYN 10 binds 202 rebases read-only\nARCH finished'))
            observed=list(steps)
            if suite=='cleanup' and label=='race':
                report=next(line for line in text.splitlines() if line.startswith('DYN unordered promoted '))
                observed[9]=report
                changes.extend((report,bad) for bad in ('DYN unordered promoted 128 nil 001',
                               'DYN unordered promoted 001 nil 126','DYN unordered promoted -01 nil 129',
                               report+'\n'+report))
            changes.extend((step,'') for step in observed)
            if suite=='relay' and status>=100:
                changes.append(('ARCH finished','DYN resolved original\nARCH finished'))
            if suite=='startup':
                changes.append(('ARCH finished','DYN Alpha first\nARCH finished'))
                if status<100:
                    changes.extend([('DYN Beta first','DYN Alpha first'),
                                    ('DYN Alpha second','DYN Alpha second\nDYN Alpha second'),
                                    ('DYN initialized once','DYN cycle deferred')])
                    alpha='DYN Alpha first\nDYN Alpha second'
                    beta='DYN Beta first\nDYN Beta second'
                    ordered=[alpha,beta] if label=='reverse' else [beta,alpha]
                    changes.append(('\n'.join(ordered),'\n'.join(reversed(ordered))))
                    changes.append((alpha,'DYN Alpha second\nDYN Alpha first'))
                    changes.append((f'exited with {status}','exited with 58' if status==57 else 'exited with 57'))
            if suite in ('objc','objects','pools','threads','tls','cleanup'):
                changes.append(('ARCH finished','DYN Child +load\nARCH finished'))
                if status<100:
                    changes.extend([('DYN Root +load\nDYN Child +load','DYN Child +load\nDYN Root +load'),
                                    ('DYN Child +load','DYN Child +load\nDYN Child +load'),
                                    (f'exited with {status}','exited with 59' if status==57 else 'exited with 57')])
            if suite=='objects':
                changes.append(('ARCH finished','DYN child freed\nARCH finished'))
                if status<100:
                    changes.extend([
                        ('DYN child freed','DYN root freed while child live'),
                        ('DYN alias is sole child owner','DYN child freed'),
                        ('DYN two objects and one retained alias','DYN two objects without alias'),
                        ('DYN root freed while child live\nDYN child freed',
                         'DYN child freed\nDYN root freed while child live')])
                else:
                    changes.append(('ARCH finished','DYN instance dispatch and ARC balanced\nARCH finished'))
            if suite=='pools':
                changes.extend([('DYN child dealloc','DYN root dealloc'),
                                ('DYN root dealloc','DYN root dealloc\nDYN root dealloc'),
                                ('ARCH finished','DYN two pools three weak slots\nARCH finished')])
                if status<100:
                    changes.extend([('DYN all weak slots nil','DYN inner weak nil outer and moved live'),
                                    ('DYN child dealloc\nDYN inner weak nil outer and moved live',
                                     'DYN inner weak nil outer and moved live\nDYN child dealloc')])
                else:
                    changes.append(('DYN early return drained both pools','DYN dealloc and pool ownership balanced'))
            if suite=='threads':
                changes.extend([('two XNU thread IDs','one XNU thread ID'),
                                ('seven batch barriers','six batch barriers'),
                                ('one dealloc','two deallocs'),('two nil reads','one nil read')])
                if status==57:
                    changes.extend([('1024 updates','1023 updates'),('1026 promotions','1025 promotions'),
                                    ('1027 releases','1026 releases')])
                    wrong='main released last' if label=='worker' else 'worker released last'
                    changes.append((steps[8],'DYN '+wrong))
                else:
                    changes.append(('short count rejected','1024 updates 1026 promotions 1027 releases'))
            if suite=='tls':
                wrong='worker inner first main outer first' if label=='race' else 'unordered pool drains'
                changes.extend([('two distinct TLS blocks','one TLS block'),
                                ('four deallocs','three deallocs'),('two TLS cleanups','one TLS cleanup'),
                                (steps[7],'DYN '+wrong),(steps[8],steps[8]+'\n'+steps[8]),
                                (steps[7]+'\n'+steps[8],steps[8]+'\n'+steps[7])])
            if suite=='cleanup':
                changes.extend([('four C++ TLS destructors','three C++ TLS destructors'),
                                ('reverse order','registration order'),('owning threads','other threads'),
                                ('two cleared TLS blocks','one cleared TLS block'),
                                ('reclaimed five pages','reclaimed four pages'),
                                ('one destruction per object','two destructions per object'),
                                (observed[9],'DYN unexpected weak outcome'),
                                (steps[6]+'\n'+steps[7],steps[7]+'\n'+steps[6])])
            for old,new in changes:
                need(old in text,('Missing control source',label,cpu,old))
                try:
                    check(text.replace(old,new,1),label,suite)
                except ValueError:
                    rejected+=1
                else:
                    raise AssertionError((label,cpu,old))
    print('PASS',len(cases),'packages,',len(cases)*len(CPUS),'original reports,',rejected,'altered reports rejected')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    modes=parser.add_mutually_exclusive_group()
    for mode in ('relay','startup','objc','objects','pools','threads','tls','cleanup'):
        modes.add_argument('--'+mode,action='store_const',dest='suite',const=mode)
    parser.add_argument('lab',type=Path)
    args=parser.parse_args()
    controls(args.lab.resolve(),args.suite)
