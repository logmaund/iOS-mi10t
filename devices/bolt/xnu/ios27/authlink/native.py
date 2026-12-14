"""Exercise the observed signing profiles with a project-owned macOS library."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from profiles import compare, digest, inventory, need

here=Path(__file__).resolve().parent
basic=[('bind','IA',0,0),('bind','IA',1,0),('bind','DA',1,37),
       ('rebase','IA',0,0),('rebase','IA',1,0),('rebase','IA',1,23),('rebase','DA',1,41)]


def slots(profiles):
    # No names, addresses or executable bytes from iOS enter the compiler.
    targets={
        ('bind','IA'):('bolt_value','m->{0}(5)==15+bolt_bias'),
        ('bind','DA'):('&bolt_bias','*m->{0}==bolt_bias'),
        ('rebase','IA'):('adjust','m->{0}(5)==6'),
        ('rebase','DA'):('&local_bias','*m->{0}==7'),
    }
    for i,(kind,key,ad,div) in enumerate(profiles):
        target,check=targets[kind,key]
        name='slot'+str(i)
        t,k=('Function',0) if key=='IA' else ('Data',2)
        yield f'SLOT({name},{t},{k},{ad},{div},{target},{check.format(name)})\n'


def run(lab):
    out=lab/'storage-lab/authlink'
    out.mkdir(parents=True,exist_ok=True)
    counts=inventory(lab)
    profiles=sorted(counts)
    diverse=sum(n for p,n in counts.items() if p[2])
    need((len(profiles),diverse)==(205,1834),'Unexpected build profile')
    results=[f'{sum(counts.values())} authenticated sites, {diverse} address-diverse, {len(profiles)} profiles']
    with tempfile.TemporaryDirectory(dir=out) as folder:
        tmp=Path(folder)
        (tmp/'slots.inc').write_text(''.join(slots(profiles)))
        def build(*args):
            subprocess.run(['/usr/bin/clang','-arch','arm64e','-mmacosx-version-min=14.0','-O2',
                            '-Wall','-Wextra','-Werror','-I',tmp,*args],cwd=tmp,check=True)
        lib=tmp/'libProbe.dylib'
        app=tmp/'fixture'
        def library(bias,dest=lib):
            build('-dynamiclib',f'-DBOLT_BIAS={bias}',here/'leaf.c',
                  '-Wl,-install_name,@loader_path/'+dest.name,'-o',dest)
        library(2)
        first=digest(lib)
        build(here/'table.c',here/'matrix.c',lib,'-o',app)
        need(compare(app,'__bolt')==basic,'Seven-slot table differs')
        need(compare(app,'__matrix')==profiles,'Compiler emitted different signing profiles')
        before=digest(app)
        def exercise(status,extra=()):
            proc=subprocess.run([app],cwd=tmp,capture_output=True,text=True,timeout=15)
            expected=['AUTH IA distinct','AUTH DA distinct','AUTH all seven slots match dyld',
                      'AUTH profile matrix matches dyld',*extra]
            need(proc.returncode==status and proc.stdout.splitlines()==expected,
                 (proc.returncode,proc.stdout,proc.stderr[:200]))
        alternate=tmp/'libAlternate.dylib'
        exercise(96)  # missing alternate
        library(2,alternate)
        exercise(99)  # distinct file, but no behavioral change
        results.append('PASS rejected missing and equivalent alternate providers')
        for bias,status,other,changed in [(2,57,4,61),(4,61,2,57)]:
            if bias==4:
                library(bias)
                need(digest(lib)!=first,'Library unchanged')
            need(digest(app)==before,'Executable changed')
            library(other,alternate)
            switch=f'AUTH live switch {status} -> {changed} -> {status}'
            exercise(status,[switch])
            results.append(switch)
            results.append(f'PASS library bias {bias}, exit {status}, seven slots and {len(profiles)} profiles match dyld')
        need(digest(app)==before,'Executable changed')
        results.append('Unchanged macOS app SHA-256 '+before)
    report='\n'.join(results)+'\n'
    (out/'native.log').write_text(report)
    print(report,end='')


if __name__=='__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve())
