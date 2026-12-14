"""Test Bolt's archived Test 10 XNU and APFS root with a QEMU-only read-only disk."""
import os, re, shutil, subprocess, sys, tempfile
from pathlib import Path
from stage import digest

CASES={
    'system':('Rave24A446.D52gOS','system', {
        'sbin/launchd':639376, 'usr/lib/dyld':1447088,
        'System/Library/CoreServices/SystemVersion.plist':573,
        'System/Library/CoreServices/SpringBoard.app/SpringBoard':139712,
        'Applications/Setup.app/Setup':4213216}),
    'cache':('Rave24A446.D52gSystemCryptex','cryptex-system', {
        'System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e':786432,
        'System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e.02':229376,
        'System/Library/CoreServices/SystemVersion.plist':573}),
    'app':('AppCryptex','cryptex-app', {
        'System/Library/Assistant/Plugins/Safari.assistantBundle/Safari':169136,
        'System/Library/PreferenceBundles/MobileSafariSettings.bundle/MobileSafariSettings':2697872})}

def check(label,log):
    volume,_,sizes=CASES[label]
    data=log.read_bytes().replace(b'\r',b'').decode(errors='replace')
    for required in ('qemu-virt', 'virtio-blk: /dev/rvblk0',f'apfs: volume 0 "{volume}"',
                     '/dev/rvblk0 on /mnt','/mnt: apfs from /dev/rvblk0,'):
        if required not in data: raise ValueError(required)
    if not re.search(r'(?m)^/mnt: apfs from /dev/rvblk0, .*read only$',data):
        raise ValueError('No read-only mount evidence')
    if any(t in data for t in ('panic(cpu','not mounted','reads DIFFER','cannot be read','not mapped')):
        raise ValueError('Volume read failure')
    for name,n in sizes.items():
        marker=f'mmap: /mnt/{name}, {n} bytes: its pages and its reads agree\n'
        if data.count(marker)!=1: raise ValueError(marker)
    print('PASS',label,len(sizes),'files',sum(sizes.values()),'bytes',flush=True)

def build(lab,work):
    src=Path(__file__).resolve().parents[1]
    original=lab/'known-good/usb-log-test10'
    subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=original,check=True)
    for f in ['bin','hakios']:
        (work/f).symlink_to(lab/f)
    for f in ['root.img','bolt.macho']:
        shutil.copyfile(original/'payload'/f,work/f)
    if digest(src/'package.py')!='e9eddb0f9b8da835e84485a05bd9b660ef4d21f923aa92a97c556fdb1200a0d1':
        raise ValueError('Review the new packaging script before rebuilding')
    s=(src/'package.py').read_text()
    s=s.replace('here=Path(__file__).resolve().parent','here=Path('+repr(str(src))+')')
    s=s.replace("gpu=0 ufs=0'", "gpu=0 ufs=0 virtio_blk=1'")
    s=s.replace("for name in ['qemu','bolt']:","for name in ['qemu']:")
    if 'virtio_blk=1' not in s or "for name in ['qemu']:" not in s:
        raise ValueError('Unexpected QEMU build options')
    (work/'qemu.py').write_text(s)
    subprocess.run([sys.executable,'-B',work/'qemu.py',work],check=True)
    return work/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'

def run(lab):
    root=lab/'ios-inputs/24A446'
    logs=root/'qemu'
    logs.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=logs) as td:
        image=build(lab,Path(td))
        for label,(_,kind,sizes) in CASES.items():
            disk=root/'images'/(kind+'.dmg')
            if not disk.is_file() or disk.is_symlink() or re.search(r'[,\s]',str(disk)):
                raise ValueError(disk)
            # The local bolt-test.sh includes only its --qemu extras on the command line.
            extra=('-global virtio-mmio.force-legacy=false '
                   f'-drive file={disk},format=raw,if=none,id=ios,readonly=on '
                   '-device virtio-blk-device,drive=ios')
            commands='mount apfs /dev/rvblk0 /mnt\ndf\n'+''.join(f'mmap /mnt/{name}\n' for name in sizes)
            log=logs/f'apfs-{label}.log'
            subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--qemu',extra,
                            '--until','a shell on the console','--type',commands,
                            '--after','8','--seconds','75','--log',log,image],
                           env=dict(os.environ,QEMU_MEMORY='3072M'),cwd=lab,check=True,timeout=145)
            check(label,log)

if __name__=='__main__':
    os.umask(0o077)
    run(Path(sys.argv[1]).resolve())
