"""Run only fresh, project-built macOS controls via the system loader."""
import hashlib, os, re, subprocess, tempfile
from pathlib import Path

here=Path(__file__).resolve().parent

def need(ok,reason):
    if not ok: raise ValueError(reason)

def child(program,expected):
    result=subprocess.run([program],cwd=program.parent,capture_output=True,text=True,timeout=12)
    need(result.returncode==expected,(program.name,expected,result.returncode,result.stderr[:200]))
    return result.stdout

def controls(lab):
    work=lab/'storage-lab/arm64e'
    work.mkdir(parents=True,exist_ok=True)
    results=[]
    for arch,status,format_id in [('arm64',65,6),('arm64e',67,12)]:
        with tempfile.TemporaryDirectory(dir=work) as td:
            tmp=Path(td)
            cc=['/usr/bin/clang','-arch',arch,'-mmacosx-version-min=14.0','-O2','-Wall','-Wextra','-Werror']
            def build(*args):
                subprocess.run([*cc,*args],check=True,cwd=tmp)
            build(here/'mac.c','-o','callback')
            output=child(tmp/'callback',status)
            description='distinct' if status==67 else 'identical'
            expected=[f'ABI {arch} entered',f'ABI callback representations {description}','ABI four calls passed']
            need(output.splitlines()==expected,output)
            results.append(output.strip())
            # Separate macOS build of the same three-source example as the chains experiment.
            source=here.parents[1]/'usb-log'
            def leaf(bias):
                build('-dynamiclib','-DBOLT_BIAS='+str(bias),source/'dynamic/calc.c',
                      '-Wl,-install_name,@loader_path/libBolt.dylib','-o','libBolt.dylib')
            leaf(2)
            build('-dynamiclib','-DSTAGE_BONUS=7',source/'multi/stage.c','libBolt.dylib',
                  '-Wl,-install_name,@loader_path/libStage.dylib','-o','libStage.dylib')
            build(here.parent/'chains/app.c','libBolt.dylib','libStage.dylib','-o','app')
            app=tmp/'app'
            sizes=subprocess.check_output([lab/'bin/llvm-objdump','--macho','--chained-fixups',
                                            'app','libStage.dylib'],text=True,cwd=tmp)
            formats=re.findall(r'pointer_format = (\d+) ',sizes)
            need(formats and set(formats)=={str(format_id)},formats)
            details=subprocess.check_output(['/usr/bin/dyld_info','-fixups','app','libStage.dylib'],
                                            cwd=tmp,text=True)
            (work/(arch+'-mac-fixups.txt')).write_text(details)
            need('_bolt_stage' in details and '_bolt_calculate' in details,'Missing imports')
            if arch=='arm64e':
                need(details.count('auth-bind')>=3 and 'auth-rebase' in details,details)
            before=hashlib.sha256(app.read_bytes()).digest()
            child(app,57)
            leaf(4)
            need(hashlib.sha256(app.read_bytes()).digest()==before,'App changed')
            child(app,61)
            results.append(f'PASS native macOS {arch} format {format_id} exits 57 and 61')
    report='\n'.join(results)+'\n'
    (work/'native.log').write_text(report)
    print(report,end='',flush=True)

if __name__=='__main__':
    import sys
    os.umask(0o077)
    controls(Path(sys.argv[1]).resolve())
