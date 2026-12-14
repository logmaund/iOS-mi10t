"""Check the expected HakiOS test program results in a serial log."""
import re


def verify(data):
    for check in (rb'fork: child \d+ saw 2 in its copy, the parent still 1',
                  rb'pipe: 7 bytes from pid \d+: bolt04',
                  rb'mach: 64 messages to itself through a port,',
                  rb'kevent: 2 timer events of 50 ms in \d+ ms; a pipe with 5 bytes in it is readable'):
        if not re.search(check,data):
            raise RuntimeError('Missing userspace result: '+repr(check))


def verify_pid1(data, dynamic=False, multi=False, runtime=False, workers=False):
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
    runtime=runtime or workers
    checks=[]
    if dynamic or multi or runtime:
        checks.append((b'BOLT08 exec /bin/bolt-dynamic\n',71))
    if multi or runtime:
        checks.extend([(b'BOLT09 exec /bin/bolt-chain\n',95),
                       (b'BOLT09 exec /bin/bolt-indirect\n',42)])
    if runtime:
        # HakiOS reports wait status shifted by eight. Require the program's
        # own successful output as well as its parent's zero exit report.
        checks.append((b'BOLT10 exec /bin/bolt-c\n'
                       b'BOLT10 Darwin C OK | page 16384 | target iPhone13,1 27.0.1 24A446\n',0))
        if body.count(b'BOLT10 exec ')!=1 or body.count(b'BOLT10 Darwin C OK')!=1:
            raise ValueError('Missing or duplicated runtime evidence')
    if workers:
        marker=(b'BOLT11 exec /bin/workers\n'
                b'WORK two workers per wave 128 jobs four thread lifetimes\n'
                b'WORK four lazy TLS allocations four destructors all pages reclaimed\n'
                b'WORK recursive entry independent locks foreign unlock rejected early return\n'
                b'WORK 1024 synchronized increments\n')
        if data.count(b'BOLT11 exec ')!=1 or data.count(b'WORK ')!=4:
            raise ValueError('Missing or duplicated worker evidence')
        checks.append((marker,0))
    cursor=0
    children=set()
    for marker,want in checks:
        if body.count(marker)!=1 or body.find(marker)<cursor:
            raise ValueError('Missing, repeated or displaced marker '+repr(marker))
        cursor=body.index(marker)+len(marker)
        match=re.match(rb'fork: child ([2-9]|[1-9]\d+) ran it and exited with (\d+)\n',body[cursor:])
        if not match or int(match[2])!=want or match[1] in children:
            raise ValueError(f'Expected distinct child returning {want} after {marker!r}')
        children.add(match[1])
        cursor+=match.end()
    if workers and not body[cursor:].startswith(b'pipe: 7 bytes from pid '):
        raise ValueError('Unexpected output between worker and pipe tests')
    if b'hakios: crash ' in body or b'ends by signal ' in body:
        raise ValueError('User process crashed during PID 1 checks')
    verify(body)
    elapsed=int(re.search(rb'kevent: 2 timer events of 50 ms in (\d+) ms;',body)[1])
    if elapsed<90 or elapsed>1500:
        raise ValueError('Unexpected timer interval')
    return elapsed
