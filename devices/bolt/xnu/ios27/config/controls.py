"""Rebuild the reference from pinned originals and recheck every saved boot."""
from test_config import IPC, RESULT, checker, host, need, reference
from verify_service import verify
from pathlib import Path
import json, os, sys
from catalog import extract
from policy import catalog_report

if __name__=='__main__':
    os.umask(0o077)
    lab=Path(sys.argv[1]).resolve()
    work=lab/'storage-lab/pac-kernel/config'
    data,rows=reference(lab)
    need((work/'jobs.dat').read_bytes()==data and (work/'vm/root.img').read_bytes().count(data)==1,
         'Original configuration data changed')
    host(work,rows)
    changes=[(line,line+'0') for line in rows+IPC]
    verify(lab,'config',['inspect','peer'],checker(rows),RESULT,changes)
    index,_=extract(lab,work.parent/'compat')
    (work/'policy-summary.json').write_text(json.dumps(catalog_report(index),indent=2)+'\n')
    print(*rows,sep='\n')
