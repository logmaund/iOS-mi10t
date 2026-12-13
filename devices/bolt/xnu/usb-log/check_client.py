"""Local-only fixture to verify the Mac Fastboot client's log request and framing."""
from pathlib import Path
import socket,subprocess,tempfile
from capture import capture,PRE,INIT,MARK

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
    POST=(b'USB log test selected\nkernel returned: log at 1234, %d bytes\n'%len(kernel)
          +b'STOPPED AT CHECKPOINT 80\n== KERNEL LOG ==\n'+kernel+b'\n== END OF LOG ==\n')
    result=capture(Path(td),fetch=fixture,pause=lambda _:None)
    assert result.read_bytes()==POST and result.with_suffix('.pre').read_bytes()==PRE
    assert result.suffix=='.log'
    cases=[(b'wrong',POST),(PRE,b'short'),(PRE,PRE),(PRE,POST[:-1]),(PRE,POST+b'x'),
           (PRE,POST.replace(MARK,b' '*len(MARK))),(PRE,POST.replace(INIT,b' '*len(INIT))),(PRE,POST.replace(b'80',b'21')),
           (PRE,POST.replace(b'fixture',b'panic(cpu',1).replace(b'fixture',b'short',1)),(PRE,POST.replace(b'fixture',b'short',1)),(PRE,POST.replace(b'fixture',b'X'*1000))]
    for pre,post in cases:
        try:
            capture(Path(td),lambda dest,timeout=0: (dest.write_bytes(post if timeout else pre),dest.read_bytes())[1],lambda _:None)
        except ValueError:
            continue
        raise RuntimeError('Bad capture accepted')
    print('PASS separate PRE/POST, bad marker and short log')
