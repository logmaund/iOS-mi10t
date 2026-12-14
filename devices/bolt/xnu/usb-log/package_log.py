"""Use the internal packager with a separate, pinned log build and output folder."""
from pathlib import Path
from hashlib import sha256
from subprocess import run
import sys
lab=Path(sys.argv[1]).resolve()
src=Path(__file__).resolve().parents[1]/'internal'
from profiles import test_number
test=test_number(sys.argv[2:])
timer=test>=6
pid1=test>=5
out=lab/f'usb-log{test:02}'
pin='c16dc4f198b7b570295487a7ecf72a845e3e859e76632a114ccfd561ebb9be23'
if test==11:
    pin='6c8817f3d729208d61568e36cc74733c79f93c140f4331e8b0df9f98d69b244d'
elif test==10:
    pin='70ba49456b6eadfb7dad71abd51d3c1b080aa3365b20173f8271efdca693175d'
elif test==9:
    pin='29f5341aff8795ed7bde958feccbffaffd7cc9fda4fd3e475a08459469e03fb1'
elif test==8:
    pin='e49b8f966dba9487fdd44de90fcde60e2811b16ba253ac3d1546a967f6c76300'
elif test==7:
    pin='ddddeb9b870f7424db10e699af46700c3cd21f11f66481bce7d27673620c24f5'
elif timer:
    pin='626c0979996928dff9331e75c49f24332a9a7966bc3a66e4608f900d4ee337c5'
elif pid1:
    pin='03e60a14482ce36cb4f0ccef54c2c5ec73238d83fc69ef95296a4812fb470d7f'
if sha256((out/'bolt.efi').read_bytes()).hexdigest()!=pin:
    raise ValueError('Unexpected log build')
for name in ['build.py','check.py']:
    text=(src/name).read_text()
    text=text.replace("lab/'internal'","lab/'usb-log04'").replace("lab/'known-good/bolt-01/BOOTAA64.EFI'","lab/'usb-log04/bolt.efi'")
    if pid1:
        text=text.replace("lab/'usb-log04","lab/'"+out.name)
    if name=='build.py':
        old='01572db0508415f194d5ee8ddbf51eb15b58a24120f7e7bfbc132ec00c02e8b2'
        if text.count(old)!=1: raise ValueError('Base packager revision changed')
        text=text.replace(old,pin)
    (out/name).write_text(text)
run([sys.executable,'-B',out/'build.py',lab,lab/'known-good/bolt-02/renegade-original.img'],check=True)
run([sys.executable,'-B',out/'check.py',lab],check=True)
