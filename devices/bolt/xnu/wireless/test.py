"""Use the actual sender and shared C++ receiver over loopback on the Mac."""
import os
from pathlib import Path
import secrets
import socket
import struct
import subprocess
import sys
from sender import LAB,OUT,pairing,media,header,take,transfer,ec,hashes

if not __debug__:
    raise RuntimeError('Run without -O')
os.umask(0o077)
here = Path(__file__).resolve().parent
os.chdir(OUT)
Path('esp').mkdir(exist_ok=True)
ssl = Path('/opt/homebrew/opt/openssl@3')
subprocess.run(['/usr/bin/clang++','-std=c++17','-Isrc','-I'+str(ssl/'include'),
                here/'bench.cpp','-L'+str(ssl/'lib'),'-lcrypto','-o','bench'],check=True)
assert (OUT/'src/stage.h').read_bytes()==(here/'stage.h').read_bytes()
disk = media()
key,link = pairing()
original = Path('initial.bin').read_bytes()
assert original[4096:]==disk[0]
Path('bad.bin').write_bytes(original[:-1]+bytes([original[-1]^1]))


def receiver(source,operation):
    with socket.socket() as server:
        server.bind(('127.0.0.1',0))
        server.listen()
        client = socket.create_connection(server.getsockname(),timeout=4)
        peer,_ = server.accept()
    with peer:
        proc = subprocess.Popen(['./bench']+([source] if source else []),
                                stdin=peer,stdout=peer,stderr=subprocess.PIPE)
    with client:
        operation(client)
    _,err = proc.communicate(timeout=10)
    assert proc.returncode==0,err
    return tuple(map(int,err.split()))


def good(sock):
    transfer(sock,key,link,disk)


erase_count = 1+(len(disk[0])+4095)//4096
for source,expected in [(None,(0,1,1,erase_count)),
                        ('initial.bin',(1,1,1,0)),('bad.bin',(0,1,1,erase_count))]:
    result = receiver(source,good)
    assert result==expected,(result,expected)
    assert Path('esp/readback.img').read_bytes()==(LAB/'esp/readback.img').read_bytes()
    print('PASS',source or 'empty flash','full 16 MiB readback, erases',result[-1])


def negative(name):
    def attempt(sock):
        sock.sendall(secrets.token_bytes(16))
        challenge = take(sock,48)[:16]
        other = ec.generate_private_key(ec.SECP256R1()) if name=='wrong key' else key
        nonce = secrets.token_bytes(16) if name=='replay' else challenge
        modified = (b'X'+disk[0][1:],*disk[1:]) if name in ('short','altered') else disk
        msg = header(other,nonce,modified)
        if name=='oversize':
            data = msg[:56]+struct.pack('<I',0x540000)+msg[60:68]
            sig = key.sign(data,ec.ECDSA(hashes.SHA256()))
            msg = data+struct.pack('<B72s3x',len(sig),sig)
        if name=='bad signature':
            msg = msg[:71]+bytes([msg[71]^1])+msg[72:]
        sock.sendall(msg)
        if name in ('short','altered'):
            assert take(sock,1)==b'W'
            sock.sendall(disk[0][:7829] if name=='short' else disk[0])
        if name=='bad duplicate':
            assert take(sock,1)==b'C'
            sock.sendall(disk[0][:-1]+bytes([disk[0][-1]^1]))
        sock.shutdown(socket.SHUT_WR)
        assert sock.recv(32)==b''
    before,ok,after,erased = receiver('initial.bin',attempt)
    assert before and not ok
    if name in ('short','altered'):
        assert not after and erased
    else:
        assert after and not erased
    print('PASS rejected',name,'mountable',bool(after))


for case in ['wrong key','replay','bad signature','oversize','short','altered','bad duplicate']:
    negative(case)
# The sender must stop before sending even the signed header to an unknown peer.
a,b = socket.socketpair()
with a,b:
    b.sendall(bytes(48))
    try:
        transfer(a,key,link,disk)
    except ValueError as err:
        assert str(err)=='Unpaired board'
    else:
        raise AssertionError('Unpaired endpoint was accepted')
    a.shutdown(socket.SHUT_WR)
    assert len(take(b,16))==16 and b.recv(1)==b''
    print('PASS unpaired receiver saw only a fresh challenge')

subprocess.run([sys.executable,here.parent/'check_disk.py',OUT],check=True)
