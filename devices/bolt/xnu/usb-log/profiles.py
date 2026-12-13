"""Explicit experiment selection keeps archived builds in separate directories."""
def test_number(options):
    choices={():4,('--pid1',):5,('--bolt-timer',):6,('--aligned',):7,('--dynamic',):8}
    if tuple(options) not in choices:
        raise ValueError('Expected no options, --pid1, --bolt-timer, --aligned or --dynamic')
    return choices[tuple(options)]
