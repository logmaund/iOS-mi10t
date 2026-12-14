"""QEMU-only EL1 feature report. No OS payload is started or written to a device."""
import os, re, subprocess, sys, tempfile
from pathlib import Path

lab=Path(sys.argv[1]).resolve()
out=lab/'storage-lab/chains'
out.mkdir(parents=True,exist_ok=True)
os.umask(0o077)

def run(cpu,efi):
    log=out/('features-'+cpu+'.log')
    subprocess.run(['bash',lab/'hakios/tools/bolt-test.sh','--until','CHAIN CPU complete','--seconds','35',
                    '--log',log,efi],cwd=lab,env=dict(os.environ,QEMU_CPU=cpu,QEMU_MEMORY='3072M'),
                   check=True,timeout=55)
    text=log.read_text(errors='replace')
    rows=re.findall(r'CHAIN CPU APA=(\d+) API=(\d+) APA3=(\d+) GPA=(\d+) GPI=(\d+) GPA3=(\d+)',text)
    if len(rows)!=1 or 'CHAIN CPU complete' not in text: raise ValueError(log)
    values=list(map(int,rows[0]))
    print(cpu,values,flush=True)
    return values

with tempfile.TemporaryDirectory(dir=out) as td:
    tmp=Path(td)
    code=tmp/'features.c'
    code.write_text(r'''
#include "efi.h"
#define REG(x) ({ uint64_t v; __asm__ volatile("mrs %0, " #x : "=r"(v)); v; })
static void put(efi_system_table *st,const char *s) {
    char16 line[100];
    unsigned n=0;
    while(s[n] && n<99) { line[n]=s[n]; ++n; }
    line[n]=0;
    st->con_out->output_string(st->con_out,line);
}
static void field(efi_system_table *st,uint64_t n) {
    n&=15;
    char tmp[3]={(char)('0'+n),0,0};
    if(n>=10) {tmp[0]='1'; tmp[1]=(char)('0'+n-10);}
    put(st,tmp);
}
efi_status EFIAPI efi_main(efi_handle image,efi_system_table *st) {
    if((REG(CurrentEL)>>2)!=1) return EFI_ERROR_BIT|3;
    uint64_t a=REG(ID_AA64ISAR1_EL1), b=REG(S3_0_C0_C6_2);
    put(st,"CHAIN CPU APA="); field(st,a>>4);
    put(st," API="); field(st,a>>8);
    put(st," APA3="); field(st,b>>12);
    put(st," GPA="); field(st,a>>24);
    put(st," GPI="); field(st,a>>28);
    put(st," GPA3="); field(st,b>>8);
    put(st,"\r\nCHAIN CPU complete\r\n");
    st->bs->stall(8000000);
    return 0;
}
''')
    efi=tmp/'BOOTAA64.EFI'
    subprocess.run([lab/'bin/clang','--target=aarch64-unknown-windows','-ffreestanding','-fno-builtin',
                    '-mgeneral-regs-only','-O2','-I',lab/'hakios/arch/arm64/boot',
                    '-c',code,'-o',tmp/'features.obj'],check=True)
    subprocess.run([lab/'bin/lld-link','/subsystem:efi_application','/entry:efi_main','/nodefaultlib',
                    '/Brepro','/out:'+str(efi),tmp/'features.obj'],check=True)
    a=run('cortex-a55',efi)
    b=run('max',efi)
    if any(a) or not any(b[:3]): raise ValueError('Check CPU model reports')
    print('PASS virtual CPU distinction. These readings do not measure the Razer.')
