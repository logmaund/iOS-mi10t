"""Local-only fixture to verify the Mac Fastboot client's log request and framing."""
from pathlib import Path
import socket,subprocess,tempfile
from capture import inspect

def take(s,n):
    b=bytearray()
    while len(b)<n:
        part=s.recv(n-len(b))
        if not part: raise EOFError
        b.extend(part)
    return bytes(b)

def packet(s,b):
    s.sendall(len(b).to_bytes(8,'big')+b)

with tempfile.TemporaryDirectory() as td, socket.socket() as listener:
    listener.bind(('127.0.0.1',0))
    listener.listen(1)
    listener.settimeout(6)
    endpoint='tcp:127.0.0.1:'+str(listener.getsockname()[1])
    dest=Path(td)/'sample'
    sample=b'USB log test selected\n== KERNEL LOG ==\n'+b'fixture\n'*2400+b'loader_return_after expired\n== END OF LOG ==\n'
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
            assert inspect(dest.read_bytes())[1]
            print('PASS local Fastboot client and parser')
        finally:
            if cli.poll() is None:cli.kill()
