"""Local-only fixture to verify the Mac Fastboot client's log request and framing."""
from pathlib import Path
import socket,subprocess,tempfile
from capture import capture,PRE,POST,TIMER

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
        sample=b'USB log test selected\n== KERNEL LOG ==\n'+b'fixture\n'*2400+b'loader_return_after expired\n== END OF LOG ==\n'
        if dest.name.endswith(".pre.partial"): sample=mode
        elif mode==PRE: sample=POST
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
    for mode in (PRE,TIMER):
        result=capture(Path(td),fetch=fixture,pause=lambda _:None)
        assert result.is_file() and result.with_suffix('.pre').read_bytes()==mode
        assert result.suffix==('.post' if mode==PRE else '.log')
    for pre,post in [(b'wrong',None),(PRE,b'short'),(PRE,PRE),(PRE,POST+b'x'),(TIMER,POST),(TIMER,b'USB log test selected\n== KERNEL LOG ==\n\n== END OF LOG ==\n')]:
        try:
            capture(Path(td),lambda dest,timeout=0: (dest.write_bytes(post if timeout else pre),dest.read_bytes())[1],lambda _:None)
        except ValueError:
            continue
        raise RuntimeError('Bad capture accepted')
    print('PASS separate PRE/POST, bad marker and short log')
