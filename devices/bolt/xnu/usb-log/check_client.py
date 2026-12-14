"""Local-only fixture to verify the Mac Fastboot client's log request and framing."""
from pathlib import Path
import socket,subprocess,sys,tempfile
import capture as protocol
protocol.configure(sys.argv[1:])
from capture import capture,PRE,INIT,MARK,PID1,TIMER

def take(s,n):
    b=bytearray()
    while len(b)<n:
        part=s.recv(n-len(b))
        if not part: raise EOFError
        b.extend(part)
    return bytes(b)

def packet(s,b):
    s.sendall(len(b).to_bytes(8,'big')+b)

def fixture(dest,timeout=0):
    with socket.socket() as listener:
        listener.bind(('127.0.0.1',0))
        listener.listen(1)
        listener.settimeout(6)
        endpoint='tcp:127.0.0.1:'+str(listener.getsockname()[1])
        sample=PRE if dest.name.endswith(".pre.partial") else POST
        with subprocess.Popen(['fastboot','-s',endpoint,'get_staged',dest],stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as cli:
            try:
                conn,_=listener.accept()
                with conn:
                    conn.settimeout(4)
                    conn.sendall(b'FB01')
                    assert take(conn,4)==b'FB01'
                    for _ in range(5):
                        n=int.from_bytes(take(conn,8),'big')
                        assert 0<n<=512
                        request=take(conn,n)
                        print(request,flush=True)
                        if request==b'upload':
                            packet(conn,b'DATA%08x'%len(sample))
                            packet(conn,sample)
                            packet(conn,b'OKAY')
                            break
                        packet(conn,b'FAILlog only')
                output=cli.communicate(timeout=5)[0]
                assert cli.returncode==0 and dest.read_bytes()==sample,output
            finally:
                if cli.poll() is None:cli.kill()

    return dest.read_bytes()

with tempfile.TemporaryDirectory() as td:
    kernel=b'fixture\n'*2400+b'\n--- kernel message buffer ---\n'+INIT+MARK
    if PID1:
        kernel=(b'user space: /sbin/launchd, pid 1, test\nBOLT05 BEGIN PID 1\n'
                b'fork: child 2 saw 2 in its copy, the parent still 1\nBOLT05 exec /bin/bolt-child\n'
                b'hakios: user exception trace\nfork: child 3 ran it and exited with 53\npipe: 7 bytes from pid 4: bolt04\n'
                b'mach: 64 messages to itself through a port, 1 ns each\n'
                b'kevent: 2 timer events of 50 ms in 100 ms; a pipe with 5 bytes in it is readable\n'
                b'BOLT05 END PID 1\n'+kernel[:-len(MARK)])
    if protocol.TEST>=8:
        kernel=kernel.replace(b'pipe: 7',b'BOLT08 exec /bin/bolt-dynamic\nfork: child 4 ran it and exited with 71\npipe: 7')
    if protocol.TEST>=9:
        kernel=kernel.replace(b'pipe: 7', b'BOLT09 exec /bin/bolt-chain\n'
                b'hakios: user exception trace\nfork: child 5 ran it and exited with 95\n'
                b'BOLT09 exec /bin/bolt-indirect\nfork: child 6 ran it and exited with 42\npipe: 7')
    if protocol.TEST>=10:
        kernel=kernel.replace(b'pipe: 7', b'BOLT10 exec /bin/bolt-c\n'
                b'BOLT10 Darwin C OK | page 16384 | target iPhone13,1 27.0.1 24A446\n'
                b'fork: child 7 ran it and exited with 0\npipe: 7')
    if protocol.TEST==11:
        kernel=kernel.replace(b'pipe: 7',b'BOLT11 exec /bin/workers\n'
                b'WORK two workers per wave 128 jobs four thread lifetimes\n'
                b'WORK four lazy TLS allocations four destructors all pages reclaimed\n'
                b'hakios: user exception trace\n'
                b'WORK recursive entry independent locks foreign unlock rejected early return\n'
                b'WORK 1024 synchronized increments\n'
                b'fork: child 8 ran it and exited with 0\npipe: 7')
    if TIMER:
        kernel=b'virtual timer on PPI 19\n'+kernel
    POST=(b'USB log test selected\nkernel returned: log at 1234, %d bytes\n'%len(kernel)
          +(b'cmdline: bolt_diag=5 -v' if PID1 else b'STOPPED AT CHECKPOINT 80')+b'\n== KERNEL LOG ==\n'+kernel+b'\n== END OF LOG ==\n')
    result=capture(Path(td),fetch=fixture,pause=lambda _:None)
    assert result.read_bytes()==POST and result.with_suffix('.pre').read_bytes()==PRE
    assert result.suffix=='.log'
    cases=[(b'wrong',POST),(PRE,b'short'),(PRE,PRE),(PRE,POST[:-1]),(PRE,POST+b'x'),
           (PRE,POST.replace(MARK,b' '*len(MARK))),(PRE,POST.replace(INIT,b' '*len(INIT))),(PRE,POST.replace(b'80',b'21')),
           (PRE,POST.replace(b'fixture',b'panic(cpu',1).replace(b'fixture',b'short',1)),(PRE,POST.replace(b'fixture',b'short',1)),(PRE,POST.replace(b'fixture',b'X'*1000))]
    if PID1:
        cases=[case for case in cases if case!=(PRE,POST)]
        for old,new in [(b'bolt_diag=5',b'bolt_diag=0'),(b'user exception trace',b'crash launchd[4]    '),(b'exited with 53',b'exited with 01'),
                        (b'100 ms',b'000 ms'),(b'BEGIN PID 1',b'BEGIN PID 2'),(b'64 messages',b'00 messages')]:
            assert old in POST
            cases.append((PRE,POST.replace(old,new)))
    if TIMER:
        cases.append((PRE,POST.replace(b'PPI 19',b'PPI 27')))
    if protocol.TEST>=8:
        for old,new in ((b'BOLT08 exec',b'BOLT07 exec'),(b'exited with 71',b'exited with 73')):
            assert old in POST
            cases.append((PRE,POST.replace(old,new)))
    if protocol.TEST>=9:
        for old,new in ((b'bolt-chain',b'bolt-chaiX'),(b'bolt-indirect',b'bolt-indirecX'),
                        (b'exited with 95',b'exited with 99'),(b'exited with 42',b'exited with 44'),
                        (b'child 6 ran',b'child 5 ran')):
            assert old in POST
            cases.append((PRE,POST.replace(old,new)))
    if protocol.TEST>=10:
        for old,new in ((b'24A446',b'24B119'),(b'16384',b'04096'),(b'BOLT10 Darwin',b'BOLT10 Failed'),
                        (b'exited with 0',b'exited with 1'),(b'child 7 ran',b'child 6 ran')):
            assert old in POST
            cases.append((PRE,POST.replace(old,new)))
    if protocol.TEST==11:
        cases.append((b'BOLT10 PRE PID 1\n',POST))
        for old,new in [(b'BOLT11 exec',b'BOLT10 exec'),(b'128 jobs',b'127 jobs'),
                        (b'four destructors',b'five destructors'),(b'reclaimed',b'unclaimed'),
                        (b'foreign unlock rejected',b'foreign unlock accepted'),
                        (b'1024 synchronized',b'1023 synchronized'),(b'child 8 ran',b'child 7 ran'),
                        (b'child 8 ran it and exited with 0',b'child 8 ran it and exited with 1')]:
            assert old in POST and len(old)==len(new)
            cases.append((PRE,POST.replace(old,new)))
    for pre,post in cases:
        try:
            capture(Path(td),lambda dest,timeout=0: (dest.write_bytes(post if timeout else pre),dest.read_bytes())[1],lambda _:None)
        except (ValueError,RuntimeError):
            continue
        raise RuntimeError('Bad capture accepted')
    print('PASS separate PRE/POST, rejected',len(cases),'invalid captures')
