"""Windows test using only an owned synthetic Python child, never WH3."""
import ctypes as C
import json,os,subprocess,sys
from pss_backend import Clone,Rejected


def child():
    buf=C.create_string_buffer(b'ABCD',32)
    print(C.addressof(buf),flush=True)
    if sys.stdin.readline().strip()!='mutate':return
    buf[0:4]=b'WXYZ'
    print('changed',flush=True)
    sys.stdin.readline()


def smoke():
    if os.name!='nt':raise OSError('Windows x64 required')
    with subprocess.Popen([sys.executable,os.path.abspath(__file__),'--fixture-child'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True) as p:
        try:
            address=int(p.stdout.readline())
            with Clone(p.pid) as c:
                assert c.read_private(address,4)==b'ABCD'
                p.stdin.write('mutate\n');p.stdin.flush()
                assert p.stdout.readline().strip()=='changed'
                assert c.read_private(address,4)==b'ABCD'
                t1=c.capture_seconds
            try:c.read_private(address,4)
            except Rejected:pass
            else:raise AssertionError('closed clone readable')
            with Clone(p.pid) as c:
                assert c.read_private(address,4)==b'WXYZ'
                t2=c.capture_seconds
            print(json.dumps({'test':'owned_child_PSS_private_clone','result':'PASS','capture_seconds':[t1,t2],'WH3_test':False}))
        finally:
            if p.poll() is None:
                try:p.stdin.write('exit\n');p.stdin.flush();p.stdin.close();p.wait(timeout=5)
                except (OSError,subprocess.TimeoutExpired):p.kill();p.wait()

if __name__=='__main__':
    if sys.argv[1:]==['--fixture-child']:child()
    elif sys.argv[1:]==['--self-test']:smoke()
    else:raise SystemExit('Only --self-test is supported; no game target.')
