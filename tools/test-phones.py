"""Check both reference boards, run the paired XNU suite, validate every guest log."""
from pathlib import Path
import argparse, os, subprocess, sys

root=Path(__file__).resolve().parents[1]
ios=root/'devices/bolt/xnu/ios27'
suites=(('arm64-objc','test_classes.py'),('services','test_services.py'),
        ('mach','test_mach.py'),('xpc','test_xpc.py'),
        ('async-ipc','test_async.py'),('plist','test_plist.py'),
        ('bplist','test_binary.py'))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--lab',type=Path,default=Path.home()/'.local/share/bolt-xnu')
    parser.add_argument('--verify-only',action='store_true',help='Recheck existing paired logs without booting')
    parser.add_argument('--startup',action='store_true',
                        help='Also compare both profiles with the local iOS 24A446 catalog and cache')
    args=parser.parse_args()
    lab=args.lab.resolve()
    os.umask(0o077)
    subprocess.run([sys.executable,'-B',root/'tools/check.py','both','--fresh'],cwd=root,check=True)
    selected=suites
    if args.startup:
        selected+=(('compat','test_compat.py'),('config','test_config.py'),('cache','test_cache.py'),
                   ('layout','test_layout.py'))
    for folder,runner in selected:
        suite=ios/folder
        modes=((),('--reuse',),('--libkernel',),('--callbacks',),('--libraries',),
               ('--threads',),('--sync',),('--dispatch',),('--blocks',),('--mainqueue',),('--runloop',),('--rpc',),('--frameworks',),('--channel',),('--queues',),('--scheduling',),('--data',),('--xpc-data',),('--xpc-values',),('--xpc-endpoints',),('--xpc-objects',),('--xpc-transfer',),('--bootstrap',),('--strings',),('--system',),('--objc-runtime',),('--tagged',),('--methods',),('--lookup',),('--instances',),('--ivars',),('--properties',),('--sb-entry',),('--sb-defaults',),('--sb-priority',),('--sb-users',),('--sb-io',),('--sb-sqlite',),('--sb-language',),('--sb-version',),('--sb-path',),('--sb-restore',),('--sb-migration',),('--sb-wallpaper',),('--sb-snapshots',),('--sb-chrono',),('--sb-uikit',),('--sb-events',),('--sb-workspace',),('--sb-composition',),('--sb-controller',),('--sb-splash',),('--sb-buttons',),('--sb-restart',),('--sb-appearance',),('--sb-preferences',),('--sb-policy',),('--sb-alerts',),('--sb-notifications',),('--sb-scene-space',),('--sb-scene-holder',),('--sb-visibility',),('--sb-scene-queue',),('--sb-root-layout',),('--sb-root-init',),('--sb-teardown',),('--sb-weak-table',),('--sb-trait-lookup',),('--sb-auto-init',),('--sb-lifetime',),('--sb-construct',),('--sb-scene-assistant',),('--sb-delegate-context',),('--sb-extended-srgb',),('--sb-colour-store',),('--sb-animation-registry',)) if folder=='layout' else ((),)
        for flags in modes:
            if not args.verify_only:
                subprocess.run([sys.executable,'-Bu',suite/runner,lab,*flags],cwd=suite,check=True)
            subprocess.run([sys.executable,'-B',suite/'controls.py',lab,*flags],cwd=suite,check=True)


if __name__=='__main__':
    main()
