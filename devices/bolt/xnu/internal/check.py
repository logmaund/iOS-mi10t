"""Cross-check the candidate with a separate LZMA and UEFI parser."""
from pathlib import Path
import subprocess
import sys
from build import verify, require, size, unpack, FVOFF, UAS, NEW, OLD, APP

lab = Path(sys.argv[1]).resolve()
out = lab/'internal'
original = (out/'renegade-original.img').read_bytes()
candidate = (out/'bolt-b.img').read_bytes()
app = (lab/'known-good/bolt-01/BOOTAA64.EFI').read_bytes()
verify(original,candidate,app)
raw,_,inner = unpack(candidate)
p = 128+FVOFF
compressed = raw[p+48:p+size(raw[p+20:p+23])]
(out/'fv.lzma').write_bytes(compressed)


def read(*args):
    return subprocess.check_output(['7zz',*args],cwd=out)


decoded = read('x','-so','fv.lzma')
require(decoded[8:]==inner,'7-Zip LZMA')
(out/'main.fv').write_bytes(decoded[8:])
read('t','-tUEFIf','main.fv')
efi = read('x','-so','-tUEFIf','main.fv','BoltDarwin.efi')
require(efi==app,'7-Zip extracted EFI')
for name in ['SimpleInitMain.efi','LinuxSimpleMassStorage.efi','Shell/1.efi']:
    data = read('x','-so','-tUEFIf','main.fv',name)
    require(data.startswith(b'MZ') and (name!='SimpleInitMain.efi' or UAS in data),name)
manager = read('x','-so','-tUEFIf','main.fv','BdsDxe.efi')
require(manager.count(APP)==manager.count(NEW)==1 and UAS not in manager and OLD not in manager,'menu')
(out/'extracted.efi').write_bytes(efi)
for pos in [8,576,2048+12345,len(candidate)-2048]:
    damaged = bytearray(candidate)
    damaged[pos] ^= 1
    try:
        verify(original,bytes(damaged),app)
    except ValueError:
        continue
    raise RuntimeError('Unexpected accepted corruption')
print('PASS independent EFI extraction, retained applications, registration and corruption checks')
