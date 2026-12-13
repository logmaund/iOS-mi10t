"""Build a smaller UEFI app with the same XNU and RAM disk as package.py."""
import hashlib,lzma,os,subprocess,sys
from pathlib import Path
here=Path(__file__).resolve().parent
lab=Path(sys.argv[1]).resolve()
stage=lab/'standalone'
lz=lab/'lz'
lz.mkdir(exist_ok=True)
rev='5e96a8279489832924056b1fa82f29d5837c9469'
for line in (here/'decoder.sha256').read_text().splitlines():
    digest,file=line.split()
    if not (lz/file).exists():
        subprocess.run(['curl','-fsSL',f'https://raw.githubusercontent.com/ip7z/7zip/{rev}/C/{file}','-o',lz/file],check=True)
    if hashlib.sha256((lz/file).read_bytes()).hexdigest()!=digest: raise ValueError(file)
def run(*args):
    subprocess.run(args,cwd=stage,check=True)
raw=(stage/'ram.bin').read_bytes()
stream=lzma.compress(raw,format=lzma.FORMAT_ALONE,preset=6)
assert lzma.decompress(stream)==raw
(stage/'ram.lzma').write_bytes(stream)
(stage/'string.h').write_text('#include <stddef.h>\nvoid *memcpy(void *,const void *,size_t);\n')
code=(stage/'one.c').read_text().replace(f'extern const uint8_t boot_blob[{len(raw)}];',f'#define COMPRESSED_SIZE {len(stream)}')
code=code.replace('/*\n * XNU loader:',(here/'unpack.h').read_text()+'\n/*\n * XNU loader:')
mark='    // Compare the whole embedded'
assert code.count(mark)==1 and 'static int unpack_kernel' in code
code=code.replace(mark,'    if(!unpack_kernel()) return stop_boot("LZMA decode failed");\n'+mark)
(stage/'packed.c').write_text(code)
(stage/'compressed.S').write_text('.section .rdata,"dr"\n.balign 16\n.globl compressed_blob\ncompressed_blob:\n.incbin "ram.lzma"\n')
cc=[lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin','-fno-stack-protector','-fshort-wchar','-mgeneral-regs-only','-O2','-I.','-I'+str(lz)]
run(*cc,'-c','compressed.S','-o','compressed.obj')
run(*cc,'-c',lz/'LzmaDec.c','-o','decode.obj')
for name in ('bolt','qemu'):
    dest=lab/'packed'/name/'EFI/BOOT/BOOTAA64.EFI'
    dest.parent.mkdir(parents=True,exist_ok=True)
    run(*cc, *(['-DBOLT'] if name=='bolt' else []), '-c','packed.c','-o','packed.obj')
    run(lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib','/base:0xA1000000','/Brepro','/out:'+str(dest),'packed.obj','compressed.obj','decode.obj')
    data=dest.read_bytes()
    assert data.count(stream)==1 and (b'Razer display or timer mismatch' in data)==(name=='bolt')
    print(name,len(data),hashlib.sha256(data).hexdigest())
