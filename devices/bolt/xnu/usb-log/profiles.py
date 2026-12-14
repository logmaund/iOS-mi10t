"""Explicit experiment selection keeps archived builds in separate directories."""
def test_number(options):
    choices={():4,('--pid1',):5,('--bolt-timer',):6,('--aligned',):7,('--dynamic',):8,('--multi',):9,('--runtime',):10}
    if tuple(options) not in choices:
        raise ValueError('Expected no options, --pid1, --bolt-timer, --aligned, --dynamic, --multi or --runtime')
    return choices[tuple(options)]
