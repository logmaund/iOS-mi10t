"""Replay retained signed import guests without building or changing their namespace."""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import sys

import constant
from experiment import boot
from paired_import import MATRIX, check_profile, digest, need, targets


def replay(lab, out):
    source = lab/'storage-lab/pac-kernel/paired-import-chains'
    need(out.parent==source.parent and out.name.startswith('paired-import-system-audit.stage')
         and out.resolve()==out and not any(out.glob('*-*.log')), 'Fresh audit stage')
    manifest = json.loads((source/'manifest.json').read_bytes())
    need(manifest['source']=='05d1e6d4a0c1cee7e9bc2cfa20bfa298eaa8f4f8' and
         constant.verify(lab,source)==manifest['boots'], 'Check retained baseline')
    plan = constant.plan_for(source)
    need(plan==manifest['plan'], 'Fixup evidence')
    rows = []
    for label in constant.LABELS:
        def exercise(pair):
            phone,cpu = pair
            key = f'profiles/{label}/{phone.name}/virtual.efi'
            image = source/key
            sha = manifest['required'][key]['sha256']
            need(digest(image)==sha, 'Unexpected guest image')
            path = out/f'{label}-{phone.name}-{cpu}.log'
            text = boot(lab,image,cpu,path,memory=phone.memory,seconds=115)
            memory = check_profile(text,phone)
            status = constant.checked(text,label,plan)
            need(digest(image)==sha, 'Image changed')
            return dict(case=label,profile=phone.name,cpu=cpu,ramMiB=memory,
                        efi=sha,log=digest(path),result=status)
        with ThreadPoolExecutor(max_workers=2) as pool:
            for row in pool.map(exercise,targets(MATRIX['baseline'])):
                print(row['case'],row['profile'],row['cpu'],row['result'],flush=True)
                rows.append(row)
    need(len(rows)==12, 'Incomplete matrix')
    with (out/'boots.json').open('x') as f:
        json.dump(rows,f,indent=1)


if __name__=='__main__':
    os.umask(0o077)
    replay(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).absolute())
