"""Compare compiler-generated relocation types without linking or executing arm64e."""
from pathlib import Path
import os, struct, subprocess, sys

here=Path(__file__).resolve().parent
lab=Path(sys.argv[1]).resolve()
out=lab/'storage-lab/chains/abi'
os.umask(0o077)

def relocations(obj,expected):
    data=obj.read_bytes()
    magic,cpu,subtype,kind,n,size=struct.unpack_from('<6I',data)
    if (magic,cpu,subtype&0xffffff,kind)!=(0xfeedfacf,0x100000c,expected,1):
        raise ValueError('Unexpected architecture')
    pos=32
    for _ in range(n):
        cmd,length=struct.unpack_from('<II',data,pos)
        if length<8 or pos+length>32+size:
            raise ValueError('Invalid load command')
        if cmd==25:
            for j in range(struct.unpack_from('<I',data,pos+64)[0]):
                s=pos+72+80*j
                if data[s:s+16].rstrip(b'\0')!=b'__data': continue
                offset,count=struct.unpack_from('<II',data,s+56)
                return sorted((addr,info>>28) for addr,info in
                              (struct.unpack_from('<II',data,offset+8*k) for k in range(count)))
        pos+=length
    raise ValueError('No data section')

for arch,subtype,kind in [('arm64',0,0),('arm64e',2,11)]:
    path=out/arch
    path.mkdir(parents=True,exist_ok=True)
    for unit,source,slots in [('app',here/'app.c',3),('stage',here/'../../usb-log/multi/stage.c',1)]:
        obj=path/(unit+'.o')
        subprocess.run([lab/'bin/clang','-target',arch+'-apple-ios16.5','-DSTAGE_BONUS=7',
                        '-ffreestanding','-fno-stack-protector','-fno-builtin','-O2',
                        '-c',source,'-o',obj],check=True)
        rows=relocations(obj,subtype)
        if rows!=[(8*i,kind) for i in range(slots)]: raise ValueError((arch,unit,rows))
        print('PASS',arch,unit,'offset and relocation type',rows)
