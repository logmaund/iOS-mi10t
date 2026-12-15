"""Paired, headless ARM64 QEMU virt profiles. No phone images or device I/O."""
from dataclasses import dataclass
from pathlib import Path
import re, subprocess, tomllib
from build import digest, need, src

DEVICES=src.parents[1]
MIB=1024*1024

@dataclass(frozen=True)
class Profile:
    name: str
    width: int
    height: int
    stride: int
    memory: int
    window: int
    core: str

    @property
    def banner(self):
        return f'PAIR {self.name} panel {self.width}x{self.height} stride {self.stride} VM {self.memory} MiB cap {self.window} MiB'


def profile(name):
    need(name in ('bolt','apollo'),'Unknown phone')
    data=tomllib.loads((DEVICES/name/'profile.toml').read_text())
    width,height=data['display']
    stride=data['stride_pixels']
    need(data['device']==name and 0<width<=stride<=4096 and 0<height<=4096,'Panel geometry')
    if name=='apollo':
        memory=data['reference_dram_bytes']//MIB
        window=data['reference_owned_bytes']//MIB
        need((memory,window)==(6144,4096),'Review Mi 10T reference')
        return Profile(name,width,height,stride*4,memory,window,'cortex-a76')
    # Retain the existing Razer test budgets, not its advertised physical RAM.
    return Profile(name,width,height,stride*4,3072,1536,'cortex-a55')


PHONES=tuple(map(profile,('bolt','apollo')))


def prepare(lab,efi,phone,folder,capture=False):
    """Recompile just the QEMU loader around the unchanged embedded ram.bin."""
    out=efi.parents[3]
    need(efi==out/'qemu/EFI/BOOT/BOOTAA64.EFI' and out.name=='standalone','Expected QEMU package')
    source=(out/'one.c').read_text()
    payload=(out/'ram.bin').read_bytes()
    need(efi.read_bytes().count(payload)==1,'Source EFI payload')
    folder.mkdir(parents=True,exist_ok=True)
    # Allocate a headless panel in loader-owned pages. Never assign a
    # physical phone address or extend the firmware's 800x600 allocation.
    header='#include "src/xnu.h"'
    hook='    PLAT=&platform_qemu_virt;'
    need(source.count(header)==source.count(hook)==1,'Check loader integration')
    source=source.replace(header,f'#undef MAX_MEM_SIZE\n#define MAX_MEM_SIZE {phone.window*MIB}ULL\n'+header)
    size=phone.stride*phone.height
    # EFI allocates 4 KiB pages. Reserve up to three extra pages so
    # a captured display never shares an XNU 16 KiB page at either end.
    pages=((size+16383)//16384)*4+3 if capture else (size+4095)//4096
    source=source.replace(hook,hook+f"""
    uint64_t panel=0;
    if(EFI_ERROR(BS->allocate_pages(AllocateAnyPages,EfiLoaderData,{pages},&panel)) || !panel)
        return stop_boot("Profile panel allocation failed");
    memset((void *)(uintptr_t)panel,0,{size});
    SCREEN.base=panel;
    SCREEN.width={phone.width};
    SCREEN.height={phone.height};
    SCREEN.stride={phone.stride};
    print("{phone.banner}\\n");
""")
    if capture:
        source=source.replace('    memset((void *)(uintptr_t)panel,',
                              '    panel=(panel+16383ULL)&~16383ULL;\n    memset((void *)(uintptr_t)panel,')
        source=source.replace('SCREEN.base=panel;', 'SCREEN.base=panel; print("PANEL address %x\\n",panel);')
    c=folder/'virtual.c'
    obj=folder/'virtual.obj'
    image=folder/'virtual.efi'
    c.write_text(source)
    subprocess.run([lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin',
                    '-fno-stack-protector','-fshort-wchar','-mgeneral-regs-only','-O1','-I',out,
                    '-c',c,'-o',obj],cwd=out,check=True)
    subprocess.run([lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib',
                    '/base:0xA1000000','/Brepro','/out:'+str(image),obj,out/'data.obj'],cwd=out,check=True)
    raw=image.read_bytes()
    need(raw.count(payload)==1 and phone.banner.encode() in raw,'Mismatched virtual payload')
    return image


def check_profile(text,phone):
    text=text.replace('\r','')
    need([line for line in text.splitlines() if line.startswith('PAIR ')]==[phone.banner],
         f'Expected one {phone.name} profile')
    panels=re.findall(r'MiniIOMobileFramebuffer: display \d+x\d+ on a panel of (\d+)x(\d+) \((\d+) bytes per row\)',text)
    need(panels==[(str(phone.width),str(phone.height),str(phone.stride))],'Kernel panel mismatch')
    windows=re.findall(r'^phys window [0-9a-f]+ size ([0-9a-f]+), claim status 0$',text,re.M)
    need(len(windows)==1,'Missing UEFI window')
    window=int(windows[0],16)
    blocks=re.findall(r'^largest free block [0-9a-f]+ size ([0-9a-f]+)$',text,re.M)
    need(len(blocks)==1 and window==min(phone.window*MIB,int(blocks[0],16)),'Unexpected RAM window')
    need(window>=1024*MIB and (phone.name!='apollo' or window==phone.window*MIB),'Insufficient RAM window')
    # The loader reserves the final MiB for panic logs.
    need(re.findall(r'^\s*memory\s+(\d+) MB$',text,re.M)==[str(window//MIB-1)],'XNU memory mismatch')
    need('Starting XNU on qemu-virt' in text and 'board      qemu-virt' in text,'Wrong board')
    return window//MIB-1


def targets(cpus):
    # The A76 is a proxy for the Mi 10T performance core. Keep both
    # profiles on the same CPU for max and ARM64e capability runs.
    return tuple((phone,phone.core if cpu=='profile-core' else cpu)
                 for cpu in cpus for phone in PHONES)


def run_profiles(lab,efi,work,label,cpus,validate,*,disk=None,seconds=42,capture=False,display=None):
    from concurrent.futures import ThreadPoolExecutor
    from experiment import boot
    before=digest(efi)
    images={}
    results=[]
    if disk is not None:
        need(disk.is_file() and not disk.is_symlink(),'Expected a regular config image')
        disk_hash=digest(disk)
        results.append(f'{label} disk SHA-256 {disk_hash}')
    for phone in PHONES:
        image=prepare(lab,efi,phone,work/'profiles'/label/phone.name,capture)
        images[phone]=(image,digest(image))
        results.append(f'{label} {phone.name} EFI SHA-256 {images[phone][1]}')

    def exercise(target):
        phone,cpu=target
        image,sha=images[phone]
        log=work/f'{label}-{phone.name}-{cpu}.log'
        if display is not None:
            need(capture,"Interactive mode requires a panel")
            text=display(lab,image,cpu,log,phone,disk,seconds)
        elif capture:
            from panel_capture import capture_boot
            text=capture_boot(boot,lab,image,cpu,log,phone,disk,seconds)
        else:
            text=boot(lab,image,cpu,log,memory=phone.memory,disk=disk,seconds=seconds)
        memory=check_profile(text,phone)
        outcome=validate(text)
        need(digest(image)==sha,'Changed profile EFI')
        return f'PASS {label} {phone.name} {cpu} {outcome} RAM {memory} MiB'

    with ThreadPoolExecutor(max_workers=2) as pool:
        for row in pool.map(exercise,targets(cpus)):
            print(row,flush=True)
            results.append(row)
    if disk is not None: need(digest(disk)==disk_hash,'Changed config image')
    need(digest(efi)==before,'Source EFI changed')
    return results


def reports(efi,work,label,cpus,lines):
    """Verify the paired images, linked payload and guest-observed geometry."""
    payload=(efi.parents[3]/'ram.bin').read_bytes()
    need(efi.read_bytes().count(payload)==1,'Reference EFI mismatch')
    for phone in PHONES:
        image=work/'profiles'/label/phone.name/'virtual.efi'
        need(lines.count(f'{label} {phone.name} EFI SHA-256 {digest(image)}')==1,'Profile hash')
        raw=image.read_bytes()
        need(raw.count(payload)==1 and phone.banner.encode() in raw,'Profile payload')
    for phone,cpu in targets(cpus):
        path=work/f'{label}-{phone.name}-{cpu}.log'
        text=path.read_bytes().decode(errors='replace').replace('\r','')
        memory=check_profile(text,phone)
        prefix=f'PASS {label} {phone.name} {cpu} '
        suffix=f' RAM {memory} MiB'
        rows=[row for row in lines if row.startswith(prefix) and row.endswith(suffix)]
        need(len(rows)==1,'Missing or duplicated paired run '+prefix)
        yield phone,cpu,path,text,rows[0][len(prefix):-len(suffix)]
