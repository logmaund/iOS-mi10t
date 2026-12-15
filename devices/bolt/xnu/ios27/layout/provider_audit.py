"""Read-only evidence from the c13efaa paired boots and the 24A446 cache."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

# Use the same local inventory and module search paths as the paired runner.
import test_layout
import buttons_model
import composition_model
import controller_model
import lifetime_model
import restart_model
import splash_model
from entry_model import export, resolve
from frameworks import need
from root_model import SB, verify_stop
from startup_source import read_source

PINS = {
    'provider_slot': (9, '50317aaf0ea60274904db07f60cf77e4f37e58e5f3429214c694ea48132885d3'),
    'provider_prefix': (88, '38cf539af90e1030ce4345337ee860b3967d9feab24dbd8dfd4dd80cfec7e811'),
    'controller_exit': (10, '71559e892213b93c18603fb9c915c9c4a2f587d930bd60538984242b12969e68'),
    'controller_lifetime': (25, '99764327568a3c53aeab4701b62071f3ae87febabf5a74764f267ecd1448ac58'),
}


def inspect_cache(lab, report):
    for key, model in [('composition', composition_model), ('controller', controller_model),
                       ('splash', splash_model), ('buttons', buttons_model), ('restart', restart_model)]:
        need(model.inspect(lab, report)[0] == report[key], 'Saved source inventory '+key)
    need(lifetime_model.inspect_delegate_context(lab, report) == report['delegate_context'],
         'Delegate source')
    s = read_source(lab, PINS, 'Application controller provenance')
    did = report['composition']['did'][0]
    status = report['composition']['status'][0]
    s.selector(did+26*4, '_startSystemStatusServerPreApplicationController')
    slot = s.code('provider_slot', status+285*4)
    provider = s.named(slot, 'STTelephonyStateProvider')
    p = s.code('provider_prefix', s.method(provider, 'init'))
    s.selector(p+19*4, 'weakObjectsHashTable')
    s.named(p+77*4, 'CoreTelephonyClient')
    s.selector(p+81*4, 'initWithQueue:')
    s.selector(p+87*4, 'setDelegate:')
    need(s.pair(slot+12, 4) == s.pair(did+59*4, 4) and s.u(s.pair(slot+12, 4)) == 1744,
         'Provider producer and consumer')
    app = s.named(did+56*4, 'SBApplicationController')
    init = s.method(app, 'initWithTelephonyStateProvider:')
    objc = '/usr/lib/libobjc.A.dylib'
    for pc, symbol in [(slot+8, '_objc_alloc_init'), (did+58*4, '_objc_alloc'),
                       (init+12*4, '_objc_retain_x2')]:
        need(resolve(s.cache, pc, s.u(pc)) == export(s.cache, objc, symbol), symbol)
    need(init == report['controller']['controller'][0], 'Controller initializer')
    s.named(init+31*4, 'SBApplicationRestrictionController')
    s.selector(init+36*4, 'initWithDataSource:telephonyStateProvider:')
    s.named(init+57*4, 'RBSProcessMonitor')
    s.selector(init+81*4, 'monitorWithConfiguration:')
    s.named(init+166*4, 'FBSApplicationLibrary')
    s.selector(init+243*4, 'allInstalledApplications')
    end = s.code('controller_exit', init+340*4)
    need(s.u(end+36) == 0xd65f0fff, 'Normal return')
    d = s.code('controller_lifetime', s.method(app, 'dealloc'))
    s.named(d+32, 'NSAssertionHandler')
    s.selector(d+40, 'currentHandler')
    s.selector(d+96, 'handleFailureInMethod:object:file:lineNumber:description:')
    need(s.string(s.ptr(s.pair(d+72)+16)) == '%@ does not dealloc', 'Controller lifetime assertion')
    print('PASS original provider, controller, lifetime, delegate and Home dependencies')
    print('Source ranges', json.dumps(s.ranges, sort_keys=True))


def inspect_bindings(lab, folder, mode):
    build = folder/mode/'build'
    text = (build/'entry_path.s').read_text()
    for member in ('entry_path.o', 'entry_lab.o'):
        data = subprocess.check_output([lab/'bin/llvm-ar', 'p', build/'libkernel-start.a', member])
        need(data == (build/member).read_bytes(), 'Archive member '+member)

    def body(name):
        marker = '_lab_'+name+':\n'
        need(text.count(marker) == 1, 'Unique routine '+name)
        return text.split(marker)[1].split('.globl')[0].splitlines()

    for name, calls in {
        'ca_did': {26:'ca_status', 58:'st_alloc', 63:'st_controller'},
        'ca_status': {287:'st_alloc'},
        'st_controller': {12:'ws_arg2', 21:'st_super', 27:'st_alloc', 36:'st_restrict',
                          81:'st_create_monitor', 170:'st_library_init'},
        'st_restrict': {31:'st_store'}, 'st_monitor': {35:'st_service'}
    }.items():
        words = body(name)
        for i, target in calls.items():
            need(words[i] == 'bl _lab_'+target, f'{mode} {name} call {i}')
    need('_lab_st_phone_class@PAGE' in body('ca_status')[285] and
         '_lab_st_app_class@PAGE' in body('ca_did')[56], 'Guest allocation tokens')
    ret = '.long 0xd65f03c0' if mode == 'baseline' else '.long 0xd65f0fff'
    need(body('st_controller')[349] == ret and body('st_restrict')[32] == '.long 0xaa1503e0'
         and body('st_monitor')[36] == '.long 0xa9467bfd', 'Guest return and helper limits')
    print('PASS', mode, 'guest startup bindings, outer return 349, helper limits 32 and 36')


def audit(lab):
    folder = lab/'storage-lab/pac-kernel/apple-sb-delegate-context'
    manifest = json.loads((folder/'manifest.json').read_text())
    need(manifest['source'] == 'c13efaa5b6ddd0d1c09ad321058413cfde28f689', 'Checkpoint')
    for key, record in manifest['required'].items():
        with (folder/key).open('rb') as stream:
            need(hashlib.file_digest(stream, 'sha256').hexdigest() == record['sha256'], key)
    inspect_cache(lab, json.loads((folder/'reference.json').read_text()))
    for mode in ('baseline', 'experimental'):
        inspect_bindings(lab, folder, mode)
    runs = [tuple(line) for line in manifest['boots']]
    need(len(set(runs)) == len(runs) == 8, 'Eight saved runs')
    for mode in ('baseline', 'experimental'):
        for profile in ('bolt', 'apollo'):
            need(sum(row[1:3] == (mode, profile) for row in runs) == 2, 'Paired CPUs')
    for passed, mode, profile, cpu in runs:
        name = f'{mode}-{profile}-{cpu}.log'
        need(passed == 'PASS' and name in manifest['required'], 'Recorded boot '+name)
        log = (folder/name).read_text()
        verify_stop(log, teardown=True, weak_table=True, trait_lookup=True, auto_init=True,
                    lifetime=True, construct=True, scene_assistant=True, delegate_context=True)
        for line in ('LIBKERNEL SB controller returned 4, 4 deferred callbacks',
                     'ROOTINIT SBApp 2360 empty then stable partial record',
                     'ROOTINIT dealloc preflight refused before storage', 'ARCH finished'):
            need(line in log, name+' '+line)
        print('PASS saved', mode, profile, cpu, 'fixture returned, delegate unentered, Home refused')


if __name__ == '__main__':
    audit(Path(sys.argv[1]).resolve())
