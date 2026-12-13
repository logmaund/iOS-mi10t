"""Give the test interpreter an MH_DYLINKER header with a Unix thread entry."""
from pathlib import Path
import struct,sys
buf=bytearray(Path(sys.argv[1]).read_bytes())
magic,cpu,_,kind,count,size=struct.unpack_from('<6I',buf)
if (magic,cpu,kind)!=(0xfeedfacf,0x100000c,2):
    raise ValueError('Unexpected interpreter format')
i=32
kinds=[]
for _ in range(count):
    cmd,n=struct.unpack_from('<2I',buf,i)
    kinds.append(cmd)
    if cmd==25 and buf[i+8:i+15]==b'__TEXT\0' and struct.unpack_from('<Q',buf,i+24)[0]!=0:
        raise ValueError('Expected a position-independent interpreter at base zero')
    i+=n
if i!=32+size or kinds.count(5)!=1 or 14 in kinds or 12 in kinds:
    raise ValueError('Unexpected interpreter dependencies or entry')
struct.pack_into('<I',buf,12,7)
Path(sys.argv[2]).write_bytes(buf)
