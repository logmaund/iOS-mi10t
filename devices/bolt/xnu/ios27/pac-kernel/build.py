"""Compile an isolated ARM64e variant of the local Test 10 source for QEMU."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys

here=Path(__file__).resolve().parent
src=here.parents[1]
kernel=Path('BUILD/obj/mach.development.bcm2837')

def digest(path):
    # Stream large read-only APFS inputs alongside the small EFI images.
    with path.open('rb') as file:
        return hashlib.file_digest(file,'sha256').hexdigest()

def need(ok,msg):
    if not ok:
        raise ValueError(msg)

def build(lab):
    work=lab/'storage-lab/pac-kernel'
    old=lab/'usb-log06'
    tree=work/'xnu'
    deps=work/'xnu-deps'
    archive=lab/'known-good/usb-log-test10'
    subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=archive,check=True)
    need(digest(old/'xnu'/kernel)==digest(archive/'payload/bolt.macho'),'Test 10 source build mismatch')
    need(digest(old/'kernel.sh')=='9b8e6db9082ed2be1d9a7abdb24ceda3bbb38a22d803cc78d0cba949bff0ffbb','Review kernel script')
    deps.mkdir(parents=True,exist_ok=True)
    need(not tree.is_symlink() and not deps.is_symlink(),'Private directories required')
    if not tree.exists():
        shutil.copytree(old/'xnu',tree,symlinks=True,ignore=shutil.ignore_patterns('.git','BUILD'))
    sdk=subprocess.check_output(['/usr/bin/xcrun','--sdk','macosx','--show-sdk-path'],text=True).strip()
    link=deps/'MacOSX26.5.sdk'
    if not link.exists():
        link.symlink_to(sdk)
    need(link.resolve()==Path(sdk).resolve(),'SDK mismatch')
    env=dict(os.environ,XNU_SRC=str(tree),XNUDEPS=str(deps),DARWIN_SDK=sdk,
             HAKIOS_DEVICES=str(src/'boards'),KCONFIG_FRAGMENTS='qemu',JOBS='9',TOOLCHAIN='apple',
             XNU_CLANG_DIR='/Library/Developer/CommandLineTools/usr/bin',
             PATH='/opt/homebrew/bin:/Library/Frameworks/Python.framework/Versions/3.14/bin:/usr/bin:/bin:/usr/sbin:/sbin',
             XNU_ARCH='arm64e',XNU_CPU_FLAGS='-march=armv8.3-a -mtune=cortex-a78 -D__ARM_ARCH_8_2__=1')
    subprocess.run(['bash',old/'kernel.sh'],cwd=lab/'hakios',env=env,check=True)
    data=(tree/kernel).read_bytes()
    need(data[8]==2 and b'__pac_keys\0' in data and b'BOLT04 checkpoint 80' in data,'Unexpected kernel')
    print('ARM64e kernel',digest(tree/kernel))

if __name__=='__main__':
    os.umask(0o077)
    build(Path(sys.argv[1]).resolve())
