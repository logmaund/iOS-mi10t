"""Monitor only the bench board's COM output and verify the Wi-Fi receipt."""
import ipaddress
import os
import socket
import subprocess
import sys
import time
import serial
from serial.tools.list_ports import comports
from sender import OUT,PAIR,ADDRESS,pairing,media,transfer

def on_stage_subnet():
    p = subprocess.run(['/usr/sbin/ipconfig','getifaddr','en0'],capture_output=True,text=True)
    return p.returncode==0 and ipaddress.ip_address(p.stdout.strip()) in ipaddress.ip_network('192.168.4.0/24')


def watch(com,prefix,seconds):
    end = time.monotonic()+seconds
    while time.monotonic()<end:
        line = com.readline().decode(errors='ignore').strip()
        if line.startswith(prefix):
            print(prefix,flush=True)
            return
        if line.startswith('STAGE verified=0'):
            raise RuntimeError('Board rejected transfer')
    raise TimeoutError('Missing '+prefix)


def main():
    os.umask(0o077)
    if sys.argv[1:] not in ([],['--join']):
        sys.exit('Usage: live.py [--join]')
    if not (PAIR/'key.der').exists():
        sys.exit('Existing local pairing required')
    key,link = pairing()
    disk = media()
    ports = [p.device for p in comports() if (p.vid,p.pid)==(0x1a86,0x55d3)]
    if len(ports)!=1:
        sys.exit('Connect only the ESP32 COM port')
    with serial.Serial(port=None,baudrate=115200,timeout=.5) as com:
        com.dtr=com.rts=False
        com.port=ports[0]
        com.open()
        print('Tap RST. Wait a second, hold BOOT for a second and release.',flush=True)
        watch(com,'STAGE ready',150)
        if '--join' in sys.argv:
            subprocess.run(['/usr/bin/swift',OUT/'join.swift'],cwd=OUT,check=True,timeout=65)
        else:
            print('Join the BoltStage network from the local wifi.txt now.',flush=True)
        end = time.monotonic()+110
        while time.monotonic()<end:
            if on_stage_subnet():
                try:
                    sock=socket.create_connection(ADDRESS,timeout=2)
                except OSError:
                    time.sleep(1)
                    continue
                with sock:
                    started = time.monotonic()
                    transfer(sock,key,link,disk)
                    print(f"Transfer and verification took {time.monotonic()-started:.1f} seconds",flush=True)
                print('Receipt verified. Rejoin normal Wi-Fi if needed.',flush=True)
                watch(com,'STAGE verified=1',8)
                watch(com,'BOOT_ENTER enabled=1',10)
                watch(com,'BOLT ready=1 bytes=5366784 radio=0 saved=1',10)
                print('PASS radio off, USB stack started, history saved',flush=True)
                return
            time.sleep(.6)
        raise TimeoutError('No connection during staging window')

if __name__=='__main__':
    main()
