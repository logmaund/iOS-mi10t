"""Make and test a local FAT16 candidate. No physical media or pairing data."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os, subprocess, sys
from pyfatfs.PyFat import PyFat
from pyfatfs.PyFatFS import PyFatFS
from test_workers import digest, need, src

EFI='EFI/BOOT/BOOTAA64.EFI'


def disk(lab):
    work=lab/'storage-lab/pac-kernel/workers'
    image=work/'media/vm/packed/bolt'/EFI
    summary=(work/'summary.log').read_text().splitlines()
    need(f'PASS packed bolt SHA-256 {digest(image)}' in summary,'Test the EFI first')
    app=image.read_bytes()
    with TemporaryDirectory(dir=work) as td:
        check=Path(td)
        (check/'esp').mkdir()
        path=check/'esp/readback.img'
        path.touch()
        fat=PyFat()
        fat.mkfs(str(path),fat_type=16,size=16*1024*1024,label='BOLTWORK')
        fat.close()
        with PyFatFS(str(path)) as fs:
            fs.makedirs('EFI/BOOT')
            fs.writebytes(EFI,app)
            fs.writebytes('README.TXT',b'Razer Phone 2 only. Darwin ARM64 workers in RAM. No iOS apps.\r\n')
        with PyFatFS(str(path),read_only=True) as fs:
            need(fs.readbytes(EFI)==app,'FAT readback')
        raw=path.read_bytes()
        need(len(raw)==16777216 and raw.count(app)==1 and raw.index(app)%512==0,'FAT layout')
        used=(len(raw.rstrip(b'\0'))+511)&~511
        before=digest(path)
        subprocess.run([sys.executable,'-B',src/'check_disk.py',check],check=True,timeout=70)
        need(digest(path)==before,'Virtual USB changed the candidate')
        log=check/'readback-boot.log'
        need(b'STOP: Razer display or timer mismatch' in log.read_bytes(),'Missing board refusal')
        path.replace(work/'workers-fat16.img')
        log.replace(work/'workers-fat16.log')
        (work/'disk.sha256').write_text(before+'  workers-fat16.img\n')
        print('PASS FAT16 readback and virtual USB refusal, occupied prefix',used,'bytes')


if __name__=='__main__':
    os.umask(0o077)
    disk(Path(sys.argv[1]).resolve())
