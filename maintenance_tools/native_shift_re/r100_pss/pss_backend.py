"""Research-only read of private PSS clone pages; no game entry point."""
import ctypes as C
import ctypes.wintypes as W
import os,time

class Rejected(ValueError): pass

class MBI(C.Structure):
    _fields_=[('BaseAddress',C.c_void_p),('AllocationBase',C.c_void_p),('AllocationProtect',W.DWORD),
              ('PartitionId',W.WORD),('RegionSize',C.c_size_t),('State',W.DWORD),('Protect',W.DWORD),('Type',W.DWORD)]

class Clone:
    """Snapshot handle is locally owned. Only clone's private pages may be read."""
    def __init__(self,pid):
        if os.name!='nt' or C.sizeof(C.c_void_p)!=8:raise OSError('requires Windows x64 Python')
        if C.sizeof(MBI)!=48:raise OSError('unexpected MEMORY_BASIC_INFORMATION ABI')
        self.k=C.WinDLL('kernel32',use_last_error=True)
        k=self.k; H=W.HANDLE; D=W.DWORD; P=C.c_void_p; S=C.c_size_t
        def proto(name,ret,args):
            fn=getattr(k,name);fn.restype=ret;fn.argtypes=args;return fn
        self.open=proto('OpenProcess',H,[D,W.BOOL,D]);self.close_handle=proto('CloseHandle',W.BOOL,[H])
        self.capture=proto('PssCaptureSnapshot',D,[H,D,D,C.POINTER(H)])
        self.query=proto('PssQuerySnapshot',D,[H,D,P,D]);self.free=proto('PssFreeSnapshot',D,[H,H])
        self.current=proto('GetCurrentProcess',H,[])
        self.vq=proto('VirtualQueryEx',S,[H,P,C.POINTER(MBI),S])
        self.rpm=proto('ReadProcessMemory',W.BOOL,[H,P,P,S,C.POINTER(S)])
        self.source=None;self.snap=H();self.clone=H()
        # QUERY_INFORMATION | CREATE_PROCESS | VM_READ; no WRITE/VM_OPERATION or privileges.
        try:
            self.source=self.open(0x400|0x80|0x10,False,pid)
            if not self.source:raise C.WinError(C.get_last_error())
            start=time.perf_counter()
            rc=self.capture(self.source,1,0,C.byref(self.snap)) # PSS_CAPTURE_VA_CLONE
            self.capture_seconds=time.perf_counter()-start
            if rc:raise OSError(rc,'PssCaptureSnapshot failed')
            rc=self.query(self.snap,1,C.byref(self.clone),C.sizeof(self.clone))
            if rc or not self.clone.value:raise OSError(rc,'PssQuerySnapshot failed')
        except BaseException:
            self.close();raise
    def close(self):
        err=0
        try:
            if self.snap.value:
                err=self.free(self.current(),self.snap)
                self.snap=W.HANDLE();self.clone=W.HANDLE()
        finally:
            if self.source:self.close_handle(self.source);self.source=None
        if err:raise OSError(err,'PssFreeSnapshot failed')
    def __enter__(self):return self
    def __exit__(self,*_):self.close()
    def query_region(self,address):
        if not self.clone.value:raise Rejected('snapshot closed')
        m=MBI()
        if self.vq(self.clone,C.c_void_p(address),C.byref(m),C.sizeof(m))!=C.sizeof(m):raise Rejected('VirtualQueryEx failed')
        return m
    @staticmethod
    def private_readable(m):
        return m.State==0x1000 and m.Type==0x20000 and not(m.Protect&0x100) and (m.Protect&0xff) in (2,4,8,0x20,0x40,0x80)
    def read_private(self,address,n):
        if type(address) is not int or type(n) is not int or not 0x10000<=address<0x800000000000 or not 1<=n<=0x100000 or address+n>0x800000000000:
            raise Rejected('noncanonical/bounded address')
        # Enforce all regions within the requested span, not only first page.
        cur=address
        while cur<address+n:
            m=self.query_region(cur);end=int(m.BaseAddress or 0)+m.RegionSize
            if end<=cur or not self.private_readable(m):raise Rejected('not committed private readable memory')
            cur=end
        buf=C.create_string_buffer(n);got=C.c_size_t()
        if not self.rpm(self.clone,C.c_void_p(address),buf,n,C.byref(got)) or got.value!=n:raise Rejected('clone read failed/partial')
        return buf.raw

