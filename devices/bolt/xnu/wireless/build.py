"""Build locally, never upload. Keep the pairing material outside the checkout."""
import os
from pathlib import Path
import secrets
import shutil
import subprocess
from sender import LAB,OUT,PAIR,pairing,media,header,serialization

os.umask(0o077)
here = Path(__file__).resolve().parent
src = OUT/'src'
src.mkdir(parents=True,exist_ok=True)
key,link = pairing()
public = key.public_key().public_bytes(serialization.Encoding.DER,
                                       serialization.PublicFormat.SubjectPublicKeyInfo)
ssid,password = (PAIR/'wifi.txt').read_text().splitlines()
def array(name,value):
    return 'static const unsigned char '+name+'[]={'+','.join(map(str,value))+'};\n'
(src/'pairing.h').write_text(array('publicKey',public)+array('linkKey',link)+
    f'static const char ssid[]="{ssid}", password[]="{password}";\n')
disk = media()
(OUT/'initial.bin').write_bytes(header(key,secrets.token_bytes(16),disk).ljust(4096,b'\xff')+disk[0])
for name in ('enter_button.h','usb_keyboard.h','local_enter.h'):
    shutil.copyfile(here.parents[3]/'bridge'/name,src/name)
for name in ('platformio.ini','wireless.csv','join.swift'):
    shutil.copyfile(here/name,OUT/name)
for name in ('stage.h','main.cpp'):
    shutil.copyfile(here/name,src/name)
with (OUT/'build.log').open('w') as log:
    subprocess.run([LAB/'.venv/bin/pio','run'],cwd=OUT,stdout=log,stderr=subprocess.STDOUT,check=True)
fw = OUT/'.pio/build/s3'
if (fw/'bootloader.bin').read_bytes()!=(LAB/'esp/.pio/build/observe/bootloader.bin').read_bytes():
    raise ValueError('Unexpected bootloader change')
app = (fw/'firmware.bin').read_bytes()
if len(app)>0x120000 or public not in app or (PAIR/'key.der').read_bytes() in app:
    raise ValueError('Unexpected app size or pairing data')
print('Firmware',len(app),'bytes. Room for',0x540000-4096-len(disk[0]),'more disk bytes.')
