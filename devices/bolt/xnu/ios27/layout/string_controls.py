"""Compile the same byte routines under local names beside host libc."""
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory


def verify_strings(work):
    from frameworks import STRING_API
    here=Path(__file__).parent
    names=sorted(s[1:] for s in STRING_API if s!='___error')
    with TemporaryDirectory(dir=work) as tmp:
        out=Path(tmp)
        (out/'string_prefix.inc').write_text(''.join(f'#define {n} guest_{n}\n' for n in names))
        (out/'string_unprefix.inc').write_text(''.join(f'#undef {n}\n' for n in names))
        binary=out/'strings'
        subprocess.run(['/usr/bin/clang','-O2','-Wall','-Wextra','-Werror','-fno-builtin',
                        '-D_FORTIFY_SOURCE=0','-I',out,'-I',work/'baseline/build',
                        '-I',here/'libkernel/libs',here/'string_controls.c','-o',binary],check=True)
        subprocess.run([binary],check=True)


def write_shared_report(work,report):
    """Intersect strong imports by provider as well as spelling."""
    import csv
    from frameworks import STRING_SHARED,need
    images=('CoreFoundation','libxpc')
    expected={(lib,symbol) for lib,names in STRING_SHARED.items() for symbol in names}
    if report.get('syscalls'):
        from frameworks import SYSTEM_SHARED
        expected.update((lib,symbol) for lib,names in SYSTEM_SHARED.items() for symbol in names)
    if report.get('objc_runtime'):
        from frameworks import OBJC_SHARED
        expected.update((lib,symbol) for lib,names in OBJC_SHARED.items() for symbol in names)
    if report.get('tagged'):
        from frameworks import OBJC,TAG_API
        expected.update((OBJC,symbol) for symbol in TAG_API)
    results=[]
    for case,inventory in report['interpreter_names'].items():
        def required(image):
            return {(r['provider'],r['symbol']) for r in report['frameworks'][image]['imports']
                    if not r['weak']}
        common=required(images[0]) & required(images[1])
        matched=set(inventory[images[0]]['matches']) & set(inventory[images[1]]['matches'])
        missing={(lib,name) for lib,name in common if name not in matched}
        need(expected<=common and not expected & missing,('Shared runtime imports',case))
        results.append(missing)
    need(len(results)==2 and results[0]==results[1],'Shared import mismatch between architectures')
    with (work/'shared-missing-imports.tsv').open('w',newline='') as f:
        rows=csv.writer(f,delimiter='\t',lineterminator='\n')
        rows.writerow(['Provider','Missing strong import in both interpreters','Required by'])
        for lib,name in sorted(results[0]):
            rows.writerow([lib,name,', '.join(images)])
    print(f'PASS {len(expected)} shared symbols matched, {len(results[0])} shared strong imports still missing')
