"""Check the expected HakiOS test program results in a serial log."""
import re


def verify(data):
    for check in (rb'fork: child \d+ saw 2 in its copy, the parent still 1',
                  rb'pipe: 7 bytes from pid \d+: bolt04',
                  rb'mach: 64 messages to itself through a port,',
                  rb'kevent: 2 timer events of 50 ms in \d+ ms; a pipe with 5 bytes in it is readable'):
        if not re.search(check,data):
            raise RuntimeError('Missing userspace result: '+repr(check))
