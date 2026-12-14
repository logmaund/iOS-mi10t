"""Explicit experiment selection keeps archived builds in separate directories."""
def test_number(options):
    choices={():4,('--pid1',):5,('--bolt-timer',):6,('--aligned',):7,('--dynamic',):8,('--multi',):9,('--runtime',):10,('--workers',):11}
    if tuple(options) not in choices:
        raise ValueError('Expected no options, --pid1, --bolt-timer, --aligned, --dynamic, --multi, --runtime or --workers')
    return choices[tuple(options)]

WORKERS_SHA='52f3e2c704fc6cfa696cdd375793025d1a247f540eb9c803d5ef2d489dc27012'
