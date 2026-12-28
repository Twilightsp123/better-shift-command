"""BSC v4.2 (Method 1 + Shift ATTACK -> EXIT MOVE 7.0s) Controller.
Commands: install | enable | disable | uninstall | stats | flags <mask> | hold_ms <ms>
NOTE: Does NOT run automatically; only for explicit user-approved live comparison.
"""
import ctypes
import ctypes.wintypes as wt
import os
import sys

DLL_PATH = os.path.abspath(
    os.environ.get(
        "BSC_V4_DLL_PATH",
        os.path.join(os.path.dirname(os.path.abspath(__file__)), "bsc_shift_fix_v4_2_1cc5f0d2.dll"),
    )
)
KERNEL32 = ctypes.WinDLL("kernel32", use_last_error=True)

PROCESS_ALL_ACCESS = 0x1F0FFF
MEM_COMMIT = 0x1000
MEM_RESERVE = 0x2000
MEM_RELEASE = 0x8000
PAGE_READWRITE = 0x04
INFINITE = 0xFFFFFFFF

KERNEL32.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
KERNEL32.OpenProcess.restype = wt.HANDLE
KERNEL32.VirtualAllocEx.argtypes = [wt.HANDLE, wt.LPVOID, ctypes.c_size_t, wt.DWORD, wt.DWORD]
KERNEL32.VirtualAllocEx.restype = wt.LPVOID
KERNEL32.VirtualFreeEx.argtypes = [wt.HANDLE, wt.LPVOID, ctypes.c_size_t, wt.DWORD]
KERNEL32.VirtualFreeEx.restype = wt.BOOL
KERNEL32.WriteProcessMemory.argtypes = [wt.HANDLE, wt.LPVOID, wt.LPCVOID, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
KERNEL32.WriteProcessMemory.restype = wt.BOOL
KERNEL32.ReadProcessMemory.argtypes = [wt.HANDLE, wt.LPCVOID, wt.LPVOID, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
KERNEL32.ReadProcessMemory.restype = wt.BOOL
KERNEL32.CreateRemoteThread.argtypes = [wt.HANDLE, wt.LPVOID, ctypes.c_size_t, wt.LPVOID, wt.LPVOID, wt.DWORD, wt.LPDWORD]
KERNEL32.CreateRemoteThread.restype = wt.HANDLE
KERNEL32.WaitForSingleObject.argtypes = [wt.HANDLE, wt.DWORD]
KERNEL32.WaitForSingleObject.restype = wt.DWORD
KERNEL32.GetExitCodeThread.argtypes = [wt.HANDLE, wt.LPDWORD]
KERNEL32.GetExitCodeThread.restype = wt.BOOL
KERNEL32.CloseHandle.argtypes = [wt.HANDLE]
KERNEL32.CloseHandle.restype = wt.BOOL
KERNEL32.GetModuleHandleW.argtypes = [wt.LPCWSTR]
KERNEL32.GetModuleHandleW.restype = wt.HMODULE
KERNEL32.GetProcAddress.argtypes = [wt.HMODULE, ctypes.c_char_p]
KERNEL32.GetProcAddress.restype = wt.LPVOID

class BscV4StatsSnapshot(ctypes.Structure):
    _fields_ = [
        ("l1_route_eval_calls", ctypes.c_uint64),
        ("l1_wedge_skips", ctypes.c_uint64),
        ("l1_wedge_kept_gentle", ctypes.c_uint64),
        ("l1_wedge_kept_special", ctypes.c_uint64),
        ("l3_calls", ctypes.c_uint64),
        ("l3_fold_cuts", ctypes.c_uint64),
        ("l3_extrap_ranks", ctypes.c_uint64),
        ("l3_wall_rollbacks", ctypes.c_uint64),
        ("l3_fallback_legacy", ctypes.c_uint64),
        ("l2_dispatch_calls", ctypes.c_uint64),
        ("l2_reassign_triggers", ctypes.c_uint64),
        ("l2_reassign_skip_special", ctypes.c_uint64),
        ("l2_pre2_calls", ctypes.c_uint64),
        ("l2_cursor_advances", ctypes.c_uint64),
        ("l4_calls_total", ctypes.c_uint64),
        ("l4_diff_seg_pairs", ctypes.c_uint64),
        ("l4_skipped_sharp", ctypes.c_uint64),
        ("l4_skipped_backward", ctypes.c_uint64),
        ("l4_kept_special", ctypes.c_uint64),
        ("l4_kept_normal", ctypes.c_uint64),
        ("l2_hairpin_jumps_blocked", ctypes.c_uint64),
        ("airborne_skips", ctypes.c_uint64),
        ("l6_queue_ticks", ctypes.c_uint64),
        ("l6_attack_tracked", ctypes.c_uint64),
        ("l6_attack_engaged_ticks", ctypes.c_uint64),
        ("l6_attack_exits_triggered", ctypes.c_uint64),
        ("l6_move_to_attack_handoffs", ctypes.c_uint64),
    ]

class MODULEENTRY32W(ctypes.Structure):
    _fields_ = [
        ("dwSize", wt.DWORD), ("th32ModuleID", wt.DWORD), ("th32ProcessID", wt.DWORD),
        ("GlblcntUsage", wt.DWORD), ("ProccntUsage", wt.DWORD),
        ("modBaseAddr", ctypes.POINTER(ctypes.c_byte)), ("modBaseSize", wt.DWORD),
        ("hModule", wt.HMODULE), ("szModule", wt.WCHAR * 256), ("szExePath", wt.WCHAR * 260),
    ]

KERNEL32.CreateToolhelp32Snapshot.argtypes = [wt.DWORD, wt.DWORD]
KERNEL32.CreateToolhelp32Snapshot.restype = wt.HANDLE
KERNEL32.Module32FirstW.argtypes = [wt.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
KERNEL32.Module32FirstW.restype = wt.BOOL
KERNEL32.Module32NextW.argtypes = [wt.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
KERNEL32.Module32NextW.restype = wt.BOOL

def find_remote_module(pid, mod_name):
    snap = KERNEL32.CreateToolhelp32Snapshot(0x18, pid)
    if snap == wt.HANDLE(-1).value:
        return 0
    me = MODULEENTRY32W()
    me.dwSize = ctypes.sizeof(me)
    base = 0
    if KERNEL32.Module32FirstW(snap, ctypes.byref(me)):
        while True:
            if me.szModule.lower() == mod_name.lower():
                base = ctypes.cast(me.modBaseAddr, ctypes.c_void_p).value
                break
            if not KERNEL32.Module32NextW(snap, ctypes.byref(me)):
                break
    KERNEL32.CloseHandle(snap)
    return base

def remote_call(hproc, fn_addr, arg_val=0):
    ht = KERNEL32.CreateRemoteThread(hproc, None, 0, ctypes.c_void_p(fn_addr), ctypes.c_void_p(arg_val), 0, None)
    if not ht:
        raise OSError(f"CreateRemoteThread failed: {ctypes.get_last_error()}")
    KERNEL32.WaitForSingleObject(ht, INFINITE)
    code = wt.DWORD(0)
    KERNEL32.GetExitCodeThread(ht, ctypes.byref(code))
    KERNEL32.CloseHandle(ht)
    return ctypes.c_int32(code.value).value

def get_export_rva(dll_path, func_name):
    ctypes.WinDLL(dll_path)
    h = KERNEL32.GetModuleHandleW(dll_path)
    fn = KERNEL32.GetProcAddress(h, func_name.encode("ascii"))
    if not fn:
        raise RuntimeError(f"Export {func_name} not found")
    return fn - h

def inject_if_needed(hproc, pid):
    mod_name = os.path.basename(DLL_PATH)
    base = find_remote_module(pid, mod_name)
    if base:
        return base
    wbytes = (DLL_PATH + "\0").encode("utf-16-le")
    rbuf = KERNEL32.VirtualAllocEx(hproc, None, len(wbytes), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)
    if not rbuf:
        raise OSError("VirtualAllocEx failed")
    written = ctypes.c_size_t(0)
    KERNEL32.WriteProcessMemory(hproc, rbuf, wbytes, len(wbytes), ctypes.byref(written))
    h_k32 = KERNEL32.GetModuleHandleW("kernel32.dll")
    p_llw = KERNEL32.GetProcAddress(h_k32, b"LoadLibraryW")
    remote_call(hproc, p_llw, rbuf)
    KERNEL32.VirtualFreeEx(hproc, rbuf, 0, MEM_RELEASE)
    base = find_remote_module(pid, mod_name)
    if not base:
        raise RuntimeError("LoadLibraryW failed in target process")
    return base

def main():
    if len(sys.argv) < 3:
        print("Usage: v4_2_loader.py <pid> <install|enable|disable|uninstall|stats|flags|hold_ms> [arg]")
        sys.exit(1)
    pid = int(sys.argv[1])
    cmd = sys.argv[2].lower()
    hproc = KERNEL32.OpenProcess(PROCESS_ALL_ACCESS, False, pid)
    if not hproc:
        raise OSError(f"OpenProcess({pid}) failed: {ctypes.get_last_error()}")
    try:
        base = inject_if_needed(hproc, pid)
        if cmd == "install":
            rc = remote_call(hproc, base + get_export_rva(DLL_PATH, "bsc_v4_install_default"), 0)
            print(f"bsc_v4_install_default rc={rc}")
        elif cmd == "enable":
            rc = remote_call(hproc, base + get_export_rva(DLL_PATH, "bsc_v4_enable"), 0)
            print(f"bsc_v4_enable rc={rc}")
        elif cmd == "disable":
            rc = remote_call(hproc, base + get_export_rva(DLL_PATH, "bsc_v4_disable"), 0)
            print(f"bsc_v4_disable rc={rc}")
        elif cmd == "flags":
            mask = int(sys.argv[3], 0)
            rc = remote_call(hproc, base + get_export_rva(DLL_PATH, "bsc_v4_set_flags"), mask)
            print(f"bsc_v4_set_flags(0x{mask:x}) rc={rc}")
        elif cmd == "hold_ms":
            ms = int(sys.argv[3], 0)
            rc = remote_call(hproc, base + get_export_rva(DLL_PATH, "bsc_v4_set_attack_exit_ms"), ms)
            print(f"bsc_v4_set_attack_exit_ms({ms}) rc={rc}")
        elif cmd == "uninstall":
            rc = remote_call(hproc, base + get_export_rva(DLL_PATH, "bsc_v4_uninstall"), 0)
            print(f"bsc_v4_uninstall rc={rc}")
        elif cmd == "stats":
            rbuf = KERNEL32.VirtualAllocEx(hproc, None, ctypes.sizeof(BscV4StatsSnapshot), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)
            remote_call(hproc, base + get_export_rva(DLL_PATH, "bsc_v4_get_stats"), rbuf)
            st = BscV4StatsSnapshot()
            rd = ctypes.c_size_t(0)
            KERNEL32.ReadProcessMemory(hproc, rbuf, ctypes.byref(st), ctypes.sizeof(st), ctypes.byref(rd))
            KERNEL32.VirtualFreeEx(hproc, rbuf, 0, MEM_RELEASE)
            for fname, _ in BscV4StatsSnapshot._fields_:
                print(f"  {fname:26s} = {getattr(st, fname)}")
        else:
            print(f"Unknown cmd: {cmd}")
            sys.exit(2)
    finally:
        KERNEL32.CloseHandle(hproc)

if __name__ == "__main__":
    main()
