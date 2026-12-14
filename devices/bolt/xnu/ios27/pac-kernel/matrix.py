"""Exercise all 205 typed pointer configurations using only static test programs."""
import os, re, subprocess, sys
from pathlib import Path
from build import digest, need
from experiment import run_pair

here=Path(__file__).resolve().parent
auth=here.parent/'authlink'
sys.path[:0]=[str(auth),str(here.parent/'arm64e')]
from native import inventory, slots
from run import build_root


def matrix(lab):
    work=lab/'storage-lab/pac-kernel'
    build=work/'matrix-root'
    build.mkdir(exist_ok=True)
    profiles=sorted(inventory(lab))
    need(len(profiles)==205,'Unexpected profile count')
    header=build/'slots.inc'
    header.write_text(''.join(slots(profiles)))
    tools=lab/'bin'
    programs={'first':2,'second':4}
    def compile_programs(bindir,call):
        for name,bias in programs.items():
            objects=[]
            for unit in ('table','leaf','matrix'):
                obj=build/(unit+str(bias)+'.o')
                call(tools/'clang','-target','arm64e-apple-ios16.5','-ffreestanding','-fno-builtin',
                     '-DGUEST','-DGUEST_MATRIX',f'-DBOLT_BIAS={bias}','-I',lab/'hakios/tools/qemu-init',
                     '-I',build,'-fno-stack-protector','-O2','-Wall','-Wextra','-Werror',
                     '-c',auth/(unit+'.c'),'-o',obj)
                objects.append(obj)
            program=bindir/name
            call('/usr/bin/ld','-static','-arch','arm64e','-platform_version','ios','16.5','16.5',
                 '-e','_start',*objects,'-o',program)
            program.chmod(0o700)
            headers=subprocess.check_output([tools/'llvm-otool','-l',program],text=True)
            need('LC_UNIXTHREAD' in headers and 'LC_LOAD_DYLIB' not in headers and
                 'LC_LOAD_DYLINKER' not in headers and program.read_bytes()[8]==2,'Expected static ARM64e')
            listing=subprocess.check_output([tools/'llvm-objdump','-d',program],text=True)
            (build/(name+'.listing')).write_text(listing)
            for op in ('pacia','pacda','autda','blraa'):
                need(re.search(r'\b'+op+r'\b',listing),op)
    root=build_root(lab,build,programs,compile_programs)
    results=['RAM disk '+digest(root),'Profile declarations '+digest(header)]
    results.extend(run_pair(lab,work,'matrix',root))
    (work/'matrix.log').write_text('\n'.join(results)+'\n')


if __name__=='__main__':
    os.umask(0o077)
    matrix(Path(sys.argv[1]).resolve())
