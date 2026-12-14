"""Exercise the read-only firmware block service on two virtual CPUs. No handset or host disks."""
import argparse, os, re, shutil, subprocess, sys
from pathlib import Path
here=Path(__file__).resolve().parent
src=here.parents[1]
sys.path.insert(0,str(here.parent))
from read_volumes import CASES
from stage import digest

LARGE='System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e.03'
# Independent host extraction of the 125 MiB subcache from the original 24A446 image.
FNV64=6336421160979014760
if not __debug__: raise RuntimeError('Assertions required')

def sub(text,old,new):
    if text.count(old)!=1: raise ValueError(old)
    return text.replace(old,new)

def build(lab,usb,*,stick=None,probe=None):
    out=lab/'storage-lab'
    hak=lab/'hakios'
    vm=out/('userspace-vm' if probe else 'stick-vm' if stick else 'vm')
    (vm/'tools').mkdir(parents=True,exist_ok=True)
    for n,source in [('bin',lab/'bin'),('hakios',hak),('kernel',hak/'kernel'),('tools/apfs',hak/'tools/apfs')]:
        if not (vm/n).exists(): (vm/n).symlink_to(source)
        assert (vm/n).resolve()==source.resolve()
    kernel=out/'xnu/BUILD/obj/mach.development.bcm2837'
    assert b'#define CONFIG_QCOM_UFS 1' in (out/'xnu-deps/boards/kconfig.h').read_bytes()
    shutil.copyfile(kernel,vm/'bolt.macho')
    shutil.copytree(hak/'tools/qemu-init',vm/'tools/qemu-init',dirs_exist_ok=True)
    script=(hak/'tools/qemu-root.sh').read_text()
    script=sub(script,'"$W/root/mnt"','"$W/root/mnt" "$W/root/cache" "$W/root/app"')
    (vm/'tools/qemu-root.sh').write_text(script)
    main=vm/'tools/qemu-init/main.c'
    text=sub(main.read_text(),r'mov x0, sp\n\tb _start_with_stack',r'mov x0, sp\n\tand sp, x0, #-16\n\tb _start_with_stack')
    insert='\tsay("a shell on the console:'
    commands=[f'mount apfs /dev/ufs_{device} /{directory}' for device,directory in NAMES.values()]
    commands+=['df']
    commands += [f'mmap /{NAMES[key][1]}/{file}' for key,(_,_,sizes) in CASES.items() for file in sizes]
    commands.append(f'mmap /cache/{LARGE}')
    code='\tsay("IOSVOL begin\\n");\n'
    for cmd in commands:
        code+='\t{ char line[]="'+cmd+'"; run(line); }\n'
    if probe:
        shutil.copyfile(probe,vm/'tools/qemu-init/resolver.c')
        code+='\textern void check_userspace(void); check_userspace();\n'
    code+='\tsay("IOSVOL end\\n");\n'
    main.write_text(sub(text,insert,code+insert))
    memory=vm/'tools/qemu-init/memory.c'
    line='\tsay("mmap: ");\n\tsay(argv[1]);'
    memory.write_text(sub(memory.read_text(),line,
        '\tif (st.size == 131072000) { say("IOSVOL fnv64 "); say_number(by_reads); say("\\n"); }\n'+line))
    files=vm/'tools/qemu-init/files.c'
    files.write_text(sub(files.read_text(),'\tlist(argv[3]);',''))
    subprocess.run(['bash',vm/'tools/qemu-root.sh',vm/'root.img'],env=dict(os.environ,XNU_CLANG_DIR=str(lab/'bin')),check=True)
    assert digest(src/'package.py')=='e9eddb0f9b8da835e84485a05bd9b660ef4d21f923aa92a97c556fdb1200a0d1'
    s=(src/'package.py').read_text()
    s=sub(s,'here=Path(__file__).resolve().parent','here=Path('+repr(str(src))+')')
    s=sub(s,"gpu=0 ufs=0'", "gpu=0 ufs=2 bootcpu=1'")
    s=sub(s,"for name in ['qemu','bolt']:","for name in ['qemu']:")
    s=sub(s,'ufs.write_text(s)',r"""start=s.index('static void\nblock_start(void)')
end=s.index('/*\n * Whether the storage could',start)
s=s[:start]+(lab/'volumes.h').read_text()+s[end:]
ufs.write_text(s)""")
    header=(here/'volumes.h').read_text()
    if stick:
        # This is still the QEMU-only target. Keep its normal build directory untouched.
        header,s=stick(header,s)
    (vm/'volumes.h').write_text(f'#define IOSVOL_LOGICAL {int(usb)}\n'+header)
    (vm/'package.py').write_text(s)
    subprocess.run([sys.executable,'-B',vm/'package.py',vm],check=True)
    return vm/'standalone/qemu/EFI/BOOT/BOOTAA64.EFI'

NAMES={'system':('iosroot','mnt'),'cache':('ioscache','cache'),'app':('iosapp','app')}

def verify(log):
    text=log.read_bytes().replace(b'\r',b'').decode(errors='replace')
    if any(x in text for x in ('panic(cpu','mount: not mounted','reads DIFFER','cannot be read','not mapped')):
        raise ValueError('Failed guest read')
    for marker in ('the kernel will run on core 1 (this is core 0)','IOSVOL 3 read-only disks',
                   'IOSVOL begin','IOSVOL end'):
        if text.count(marker)!=1: raise ValueError(marker)
    section=text.split('IOSVOL begin')[1].split('IOSVOL end')[0]
    if section.count(f'IOSVOL fnv64 {FNV64}\n')!=1 or section.count(
            f'mmap: /cache/{LARGE}, 131072000 bytes: its pages and its reads agree\n')!=1:
        raise ValueError('Large subcache mismatch')
    for key,(dev,folder) in NAMES.items():
        if text.count(f'apfs: volume 0 "{CASES[key][0]}"')!=1: raise ValueError('Volume identity '+key)
        if not re.search(rf'(?m)^/{folder}: apfs from /dev/ufs_{dev}, .*read only$',section):
            raise ValueError(dev)
        for name,size in CASES[key][2].items():
            expected=f'mmap: /{folder}/{name}, {size} bytes: its pages and its reads agree'
            if section.count(expected)!=1: raise ValueError(expected)
    print('PASS three read-only mounts, 10 file checks and 125 MiB subcache matching host FNV-1a')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('lab',type=Path)
    parser.add_argument('--usb',action='store_true',help='Use one read-only GPT disk over emulated USB')
    options=parser.parse_args()
    os.umask(0o077)
    lab=options.lab.resolve()
    out=lab/'storage-lab'
    hak=lab/'hakios'
    media=lab/'ios-inputs/24A446/images'
    if options.usb:
        from disk import verify as verify_disk
        drives=[('media',verify_disk(out/'ios27-readonly.img'),'usb-storage,removable=on')]
        log=out/'usb.log'
    else:
        drives=[(name,media/(kind+'.dmg'),'virtio-blk-pci') for name,(_,kind,_) in CASES.items()]
        log=out/'firmware.log'
    args=[]
    for name,disk,controller in drives:
        if not disk.is_file() or disk.is_symlink() or re.search(r'[,\s]',str(disk)): raise ValueError(disk)
        args+=['-drive',f'file={disk},format=raw,if=none,id={name},readonly=on','-device',f'{controller},drive={name}']
    image=build(lab,options.usb)
    subprocess.run(['bash',hak/'tools/bolt-test.sh','--cpus','2','--qemu',' '.join(args),
                    '--until','IOSVOL end|panic\\(|a shell on the console','--after','2','--seconds','60',
                    '--log',log,image],cwd=lab,env=dict(os.environ,QEMU_MEMORY='3072M'),check=True,timeout=100)
    verify(log)
