"""Check the expected HakiOS test program results in a serial log."""
import re


def verify(data):
    for check in (rb'fork: child \d+ saw 2 in its copy, the parent still 1',
                  rb'pipe: 7 bytes from pid \d+: bolt04',
                  rb'mach: 64 messages to itself through a port,',
                  rb'kevent: 2 timer events of 50 ms in \d+ ms; a pipe with 5 bytes in it is readable'):
        if not re.search(check,data):
            raise RuntimeError('Missing userspace result: '+repr(check))


def verify_pid1(data, dynamic=False):
    """Require actual command output between the diagnostic boundaries."""
    start,end=b'BOLT05 BEGIN PID 1\n',b'BOLT05 END PID 1\n'
    data=data.replace(b'\r',b'')
    if data.count(start)!=1 or data.count(end)!=1 or data.index(start)>=data.index(end):
        raise ValueError('Missing or repeated PID 1 diagnostic boundaries')
    before,body=data.split(start)
    if b'user space: /sbin/launchd, pid 1,' not in before:
        raise ValueError('Missing PID 1 banner')
    body=body.split(end)[0]
    # The physical console interleaves HakiOS fault trace lines with PID 1 output.
    # Keep every result and crash intact. Ignore only the trace lines.
    body=re.sub(rb'(?m)^hakios: user exception [^\n]*\n',b'',body)
    if not re.search(rb'BOLT05 exec /bin/bolt-child\nfork: child (?:[2-9]|[1-9]\d+) ran it and exited with 53\n',body):
        raise ValueError('Independent Mach-O program did not confirm Darwin and parent PID 1')
    if dynamic:
        marker=b'BOLT08 exec /bin/bolt-dynamic\n'
        if body.count(marker)!=1 or not re.match(
                rb'fork: child (?:[2-9]|[1-9]\d+) ran it and exited with 71\n',body.split(marker)[1]):
            raise ValueError('Dynamic Mach-O program did not return 71')
    if b'hakios: crash ' in body or b'ends by signal ' in body:
        raise ValueError('User process crashed during PID 1 checks')
    verify(body)
    elapsed=int(re.search(rb'kevent: 2 timer events of 50 ms in (\d+) ms;',body)[1])
    if elapsed<90 or elapsed>1500:
        raise ValueError('Unexpected timer interval')
    return elapsed
