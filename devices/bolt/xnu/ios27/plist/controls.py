"""Check the XML policy volumes and reject incorrect service transcripts."""
from pathlib import Path
import sys
from test_plist import RESULT, VARIANTS, check, config, fingerprint
from verify_volumes import verify_volumes


def changes(v,text):
    other=next(x for x in VARIANTS if x!=v)
    policy='KeepAlive restored' if v=='primary' else 'RunAtLoad left'
    return (
        ('virtio_blk=1','virtio_blk=0'),
        ('virtio-blk: /dev/rvblk0','missing'),
        ('IPC plist defaults and rejection checks passed',''),
        (fingerprint(config(v)),fingerprint(config(other))),
        ('IPC startup ','IPC unexpected startup '),
        (policy,'wrong policy'),
        ('Disabled blocked','Disabled allowed'),
        ('lookup started idle service','lookup reused active service'),
        ('verified 12 and 18','verified 12 and 17'),
        ('exited with 0','exited with 33'),
        ('a shell on the console',''),
        ('ARCH finished','panic(guest)\nARCH finished'))


def verify(lab):
    work=lab/'storage-lab/pac-kernel/plist'
    volumes={}
    for v in VARIANTS:
        data=config(v)
        volumes[v]=(work/f'{v}-{fingerprint(data)}.apfs',data)
    verify_volumes(lab,work,volumes,check,RESULT,changes)


if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve())
