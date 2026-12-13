"""Test removable-media startup with no data preloaded into guest RAM."""
from pathlib import Path
import os,sys,subprocess
lab=Path(sys.argv[1]).resolve()
repo=lab/'hakios'
runner=repo/'tools/qemu-kernel.sh'
s=runner.read_text()
s=s[:s.index('# a payload where the loader')] + '''mkdir -p "$W/esp/EFI/BOOT"
cp "$kernel" "$W/esp/EFI/BOOT/BOOTAA64.EFI"
''' + s[s.index('cp "${firmware%CODE.fd}VARS.fd"'):]
s=s.replace('-drive "file=fat:rw:$W/esp,format=raw,if=virtio"', '-device qemu-xhci -drive "file=fat:rw:$W/esp,format=raw,if=none,id=key" -device usb-storage,drive=key')
s=s.replace('-device "loader,file=$W/payload.bin,addr=$QEMU_PAYLOAD_BASE,force-raw=on"','-nic none')
s=s.replace('with_devices=1','with_devices=')
assert 'loader,file=' not in s and 'usb-storage' in s
script=runner.with_name('bolt-test.sh')
script.write_text(s.replace('"${devices[@]}"',''))
os.environ['QEMU_MEMORY']='3072M'
for mode in ['bolt','qemu']:
    target=lab/(sys.argv[2] if len(sys.argv)>2 else 'standalone')/mode/'EFI/BOOT/BOOTAA64.EFI'
    marker='Razer display or timer mismatch' if mode=='bolt' else 'a shell on the console'
    log=lab/(mode+'-usb.log')
    args=['bash',script,'--until',marker,'--seconds','75','--log',log]
    if mode=='qemu': args+=['--type',r'uptime\nps\n','--screen',lab/'usb.png']
    subprocess.run(args+[target],cwd=lab,check=True)
    data=log.read_bytes()
    if mode=='bolt':
        assert b'jumping to' not in data
    else:
        for expected in (b'Darwin Kernel Version 12377.121.6',b'launchd',b'kernel_task',b'up 0 min'):
            assert expected in data,expected
        assert b'panic(' not in data
    print('PASS',mode,flush=True)
