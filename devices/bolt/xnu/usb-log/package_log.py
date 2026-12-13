"""Use the internal packager with a separate, pinned log build and output folder."""
from pathlib import Path
from hashlib import sha256
from subprocess import run
import sys
lab=Path(sys.argv[1]).resolve()
src=Path(__file__).resolve().parents[1]/'internal'
out=lab/'usb-log03'
pin='089f3e773a12768f3250cda9099766cbb3cbb1f2561490a78ecf9d6c6591a6c5'
if sha256((out/'bolt.efi').read_bytes()).hexdigest()!=pin:
    raise ValueError('Unexpected log build')
for name in ['build.py','check.py']:
    text=(src/name).read_text()
    text=text.replace("lab/'internal'","lab/'usb-log03'").replace("lab/'known-good/bolt-01/BOOTAA64.EFI'","lab/'usb-log03/bolt.efi'")
    if name=='build.py':
        old='01572db0508415f194d5ee8ddbf51eb15b58a24120f7e7bfbc132ec00c02e8b2'
        if text.count(old)!=1: raise ValueError('Base packager revision changed')
        text=text.replace(old,pin)
    (out/name).write_text(text)
run([sys.executable,'-B',out/'build.py',lab,lab/'known-good/bolt-02/renegade-original.img'],check=True)
run([sys.executable,'-B',out/'check.py',lab],check=True)
