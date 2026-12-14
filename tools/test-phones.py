"""Check both reference boards, run the paired XNU suite, validate every guest log."""
from pathlib import Path
import argparse, os, subprocess, sys

root=Path(__file__).resolve().parents[1]
suite=root/'devices/bolt/xnu/ios27/arm64-objc'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--lab',type=Path,default=Path.home()/'.local/share/bolt-xnu')
    parser.add_argument('--verify-only',action='store_true',help='Recheck existing paired logs without booting')
    args=parser.parse_args()
    lab=args.lab.resolve()
    os.umask(0o077)
    subprocess.run([sys.executable,'-B',root/'tools/check.py','both','--fresh'],cwd=root,check=True)
    if not args.verify_only:
        subprocess.run([sys.executable,'-Bu',suite/'test_classes.py',lab],cwd=suite,check=True)
    subprocess.run([sys.executable,'-B',suite/'controls.py',lab],cwd=suite,check=True)


if __name__=='__main__':
    main()
