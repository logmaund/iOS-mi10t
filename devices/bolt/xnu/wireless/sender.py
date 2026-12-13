"""Send the local Bolt FAT16 image only to the paired staging board."""
import hashlib
import hmac
import os
from pathlib import Path
import secrets
import socket
import struct
import sys
import time

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from pyfatfs.PyFatFS import PyFatFS

LAB = Path.home()/'.local/share/bolt-xnu'
OUT = LAB/'wireless'
PAIR = OUT/'pair'
ADDRESS = ('192.168.4.1', 37651)
MAX = 0x540000 - 4096
GOLD = '01572db0508415f194d5ee8ddbf51eb15b58a24120f7e7bfbc132ec00c02e8b2'


def pairing():
    if not PAIR.exists():
        PAIR.mkdir(mode=0o700)
        signer = ec.generate_private_key(ec.SECP256R1())
        (PAIR/'key.der').write_bytes(signer.private_bytes(
            serialization.Encoding.DER, serialization.PrivateFormat.PKCS8,
            serialization.NoEncryption()))
        (PAIR/'link.bin').write_bytes(secrets.token_bytes(32))
        ssid = 'BoltStage-' + secrets.token_hex(3)
        (PAIR/'wifi.txt').write_text(ssid + '\n' + secrets.token_hex(12) + '\n')
    for p in [PAIR, PAIR/'key.der', PAIR/'link.bin', PAIR/'wifi.txt']:
        if p.stat().st_mode & 0o077:
            raise PermissionError('Pairing files must be private')
    return (serialization.load_der_private_key((PAIR/'key.der').read_bytes(),None),
            (PAIR/'link.bin').read_bytes())


def media():
    image = LAB/'esp/bolt.img'
    raw = image.read_bytes()
    with PyFatFS(str(image),read_only=True) as fs:
        app = fs.readbytes('EFI/BOOT/BOOTAA64.EFI')
    pe = struct.unpack_from('<I',app,60)[0]
    first = raw.index(app)
    data = raw.rstrip(b'\0')
    data = data.ljust((len(data)+511)&~511,b'\0')
    if (len(raw)!=16777216 or len(data)>MAX or raw.count(app)!=1 or first%512
        or len(app)%512 or app[:2]!=b'MZ' or app[pe:pe+6]!=b'PE\0\0d\xaa'
        or b'Razer display or timer mismatch' not in app
        or hashlib.sha256(app).hexdigest()!=GOLD
        or hashlib.sha256(raw).hexdigest()!='7db3078be43b8418835d43880b67d0e7d4e99a6c59fb4b4909bc555d54859ac6'):
        raise ValueError('This bench test only accepts the known-good Razer XNU disk')
    return data,first//512,(first+len(app))//512-1


def header(key,nonce,disk):
    data,first,last = disk
    msg = struct.pack('<8s16s32sIII',b'BOLTUSB1',nonce,hashlib.sha256(data).digest(),
                      len(data),first,last)
    sig = key.sign(msg,ec.ECDSA(hashes.SHA256()))
    return msg + struct.pack('<B72s3x',len(sig),sig)


def take(sock,n):
    result = bytearray()
    while len(result)<n:
        block = sock.recv(n-len(result))
        if not block:
            raise ConnectionError('Short reply')
        result.extend(block)
    return bytes(result)


def transfer(sock,key,link,disk):
    sock.settimeout(90)
    request = secrets.token_bytes(16)
    sock.sendall(request)
    nonce = take(sock,16)
    if not hmac.compare_digest(take(sock,32),hmac.digest(link,b'H'+request+nonce,'sha256')):
        raise ValueError('Unpaired board')
    sock.sendall(header(key,nonce,disk))
    mode = take(sock,1)
    if mode not in (b'C',b'W'):
        raise ValueError('Manifest rejected')
    data = disk[0]
    for start in range(0,len(data),65536):
        sock.sendall(data[start:start+65536])
    receipt = take(sock,32)
    expected = hmac.digest(link,b'R'+request+nonce+mode+hashlib.sha256(data).digest(),'sha256')
    if not hmac.compare_digest(receipt,expected):
        raise ValueError('No verified receipt')
    print('PASS',len(data),'bytes', 'compared' if mode==b'C' else 'written',
          'and verified on receiver',flush=True)
    return mode


if __name__=='__main__':
    os.umask(0o077)
    if not (PAIR/'key.der').exists():
        sys.exit('Run build.py first')
    key,link = pairing()
    disk = media()
    print('Join the BoltStage Wi-Fi network now. Waiting up to two minutes.',flush=True)
    until = time.monotonic()+120
    while time.monotonic()<until:
        try:
            sock = socket.create_connection(ADDRESS,timeout=1)
        except OSError:
            time.sleep(1)
            continue
        with sock:
            transfer(sock,key,link,disk)
        break
    else:
        sys.exit('No connection to the board. No transfer started.')
