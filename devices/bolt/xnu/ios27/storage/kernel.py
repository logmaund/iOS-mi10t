"""Build a separate QEMU kernel with the UEFI storage client enabled."""
import hashlib,sys
from pathlib import Path
src=Path(__file__).resolve().parents[2]/'usb-log/kernel.py'
if hashlib.sha256(src.read_bytes()).hexdigest()!='997aa43b4d9ed56113f426c3ed7096831196e6d573817e2189c9b9d54e3d82e5':
    raise ValueError('Review updated Test 06 builder')
lab=Path(sys.argv[1]).resolve()
out=lab/'storage-lab'
out.mkdir(exist_ok=True)
fragment=out/'storage.config'
fragment.write_text('CONFIG_QCOM_UFS=y\nCONFIG_QCOM_GCC=y\n')
text=src.read_text().replace("out = lab / ('usb-log06' if timer else 'usb-log04')","out = lab/'storage-lab'")
text=text.replace("KCONFIG_FRAGMENTS='qemu'", "KCONFIG_FRAGMENTS="+repr('qemu '+str(fragment)))
text=text[:text.index("payload = out / 'payload'")]
if "out = lab/'storage-lab'" not in text or str(fragment) not in text: raise ValueError('Isolation check')
sys.argv=[str(src),str(lab),'--bolt-timer']
exec(compile(text,str(src),'exec'),{'__file__':str(src),'__name__':'__main__'})
