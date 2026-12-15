"""Read-only UIKit to AnimationKit type and conformance graph, 24A446 only."""
from entry_model import export, resolve
from frameworks import need
from startup_source import read_source

KIT = '/System/Library/PrivateFrameworks/AnimationKit.framework/AnimationKit'
PINS = {
    'tail': (16, 'ecb50bc0f094d4a53ccb9529d52f57b9ca5447d61c8b0e2c9e1349600f72ef58'),
    'registry': (9, 'aff555580a76c7ccf12997920c80bc3517adb394ff738758abfd3ee8721db92e'),
    'definition': (9, '9ca1064fd3542b36ea9c51df6e2b85cd28066b4ea0e2b4e74c6514eb3a703c1a'),
    'witness': (21, '84c99b6b7d4b95d6eeb6e9d7eb5d9bbd56485b8b5049be3a96f7be14f4c5bfe7'),
    'setter': (8, '7f6dcdaf985c7f6dcb9b6d381be14ef1b64e090a7552aa3936a721a7f21885bf'),
    'registry_type': (18, 'a563e31bd9dbff759927e1428a00c63c46647144d2e3d2a7b3ba19c77d7984bd'),
    'definition_type': (18, 'c02d1a32413e10a95fd6c7afd8982fd04dd57d0dcbcc9484e5b9f8e6fd987ca1'),
    'descriptor': (11, 'f70e94ef0e2a98f99afa7b21e2d73646da2fd7345df1635aa2af74b9ddeb6b51'),
    'protocol': (15, 'a07d5c7663a1451a71d7784773696ae13519af6f3910cbefa10bec2659ee05c3'),
    'definition_info': (6, '3ba0c54cd25f0ec63400ae9bf0664529032e8059a32fe9e3bf98e567ae2873bb'),
    'registry_info': (6, '0ccf0d5a48d58578ab9b176af0bad9aba9888451ed947b4707b12c820101a50c'),
    'slot': (4, '374708fff7719dd5979ec875d56cd2286f6d3cf7ec317a3b25632aab28ec37bb'),
    'witness_slot': (2, 'af5570f5a1810b7af78caf4bc70a660f0df51e42baf91d4de5b2328de0e83dfc'),
}


def inspect(lab, report):
    from composition_model import UI
    s = read_source(lab, PINS, 'AnimationKit')
    def rel(pc):
        return pc + ((s.u(pc) ^ 0x80000000) - 0x80000000)
    def indirect(pc):
        need(s.u(pc) & 1, 'Expected indirect Swift descriptor')
        return s.ptr(rel(pc) - 1)
    def call(pc):
        return resolve(s.cache, pc, s.u(pc))
    def context(addr, module, name):
        need(s.string(rel(addr + 8)) == name and
             s.string(rel(rel(addr + 4) + 8)) == module, 'Swift identity ' + name)

    view = export(s.cache, UI, '_OBJC_CLASS_$_UIView')
    entry = s.method(s.ptr(view), 'initialize')
    tail = s.code('tail', s.target(entry + 51*4))
    need(report['colour_store']['ranges']['tail'] == s.ranges['tail'], 'UIView tail mismatch')
    registry = s.code('registry', call(tail + 20))
    definition = s.code('definition', call(tail + 28))
    witness = s.code('witness', call(tail + 36))
    setter = s.code('setter', call(tail + 48))
    need(registry == export(s.cache, KIT, '_$s12AnimationKit08PlatformA12HostRegistryCMa')
         and setter == export(s.cache, KIT,
            '_$s12AnimationKit08PlatformA12HostRegistryC13setDefinitionyyAA0cadG0_pXpFZ'),
         'Registry accessor or setter')
    for key, accessor, module, name in [
            ('registry', registry, 'AnimationKit', 'PlatformAnimationHostRegistry'),
            ('definition', definition, 'UIKit', 'UIKitPlatformAnimationHostDefinition')]:
        need(call(accessor + 20) == export(s.cache, '/usr/lib/libobjc.A.dylib', '_objc_opt_self'),
             'Class metadata accessor')
        cls = s.code(key + '_type', s.pair(accessor + 12))
        info = s.code(key + '_info', s.ptr(cls + 64))
        context(info, module, name)
        need(rel(info + 12) == accessor, 'Metadata backlink')
    need(call(witness + 28) == definition and call(witness + 56) ==
         export(s.cache, '/usr/lib/swift/libswiftCore.dylib', '_swift_getWitnessTable'),
         'Swift conformance request')
    s.code('witness_slot', s.pair(witness, 8))
    need(s.pair(witness, 8) == s.pair(witness + 60), 'Witness cache location')
    desc = s.code('descriptor', s.pair(witness + 36))
    proto = s.code('protocol', indirect(desc))
    context(proto, 'AnimationKit', 'PlatformAnimationHostDefinition')
    need(rel(desc + 4) == info and s.u(desc + 8) == 0 and s.u(desc + 12) == 0x30000
         and s.u(desc + 16) == s.u(proto + 16) == 3, 'Resilient conformance')
    # Match the three requirement records, without calling any implementation.
    for i in range(3):
        member = desc + 20 + 8*i
        need(indirect(member) == proto + 36 + 8*i and s.u(member + 4),
             'Protocol requirement order')
    slot = s.code('slot', s.pair(setter, 8))
    need(slot == s.pair(setter + 16), 'First-definition slot mismatch')
    return dict(ranges=s.ranges, nativeWitness=False, definition='UIKitPlatformAnimationHostDefinition')


def header(model):
    rows = ',\n'.join('    {%dULL,%dULL,%dULL}' % tuple(values)
                       for values in model['ranges'].values())
    return ('#define LAB_ANIMATION_REGISTRY 1\n'
            'static const unsigned long long animation_ranges[][3]={\n' + rows + '\n};\n')
