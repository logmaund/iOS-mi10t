"""Run the exact ESP32 FAT image on a different board. It must refuse handoff."""
import subprocess,sys,tempfile,time
from pathlib import Path

lab=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(dir='/tmp') as td:
    space=Path(td)
    flash=space/'vars.fd'
    with flash.open('wb') as f: f.truncate(64*1024*1024)
    log=lab/'readback-boot.log'
    args=['qemu-system-aarch64','-M','virt,gic-version=3','-cpu','cortex-a76','-m','3072M','-accel','tcg',
          '-drive','if=pflash,format=raw,readonly=on,file=/opt/homebrew/share/qemu/edk2-aarch64-code.fd',
          '-drive',f'if=pflash,format=raw,file={flash}','-device','ramfb','-device','qemu-xhci',
          '-drive',f'if=none,id=esp,readonly=on,format=raw,file={lab}/esp/readback.img',
          '-device','usb-storage,drive=esp','-display','none','-monitor','none','-nic','none',
          '-serial',f'file:{log}','-no-reboot']
    log.write_bytes(b'')
    vm=subprocess.Popen(args)
    try:
        until=time.monotonic()+50
        while vm.poll() is None and time.monotonic()<until:
            data=log.read_bytes()
            if b'Razer display or timer mismatch' in data and b'jumping to' not in data:
                print('PASS: USB booted the exact ESP32 FAT image and declined the non-Razer board')
                break
            time.sleep(.3)
        else: raise SystemExit('Expected board refusal missing, inspect readback-boot.log')
    finally:
        if vm.poll() is None: vm.terminate()
        vm.wait(timeout=8)
