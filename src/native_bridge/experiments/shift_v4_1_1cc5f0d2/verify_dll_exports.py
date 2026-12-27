"""Offline DLL ABI & version-guard smoke test (loads DLL in python.exe — zero game access)."""
import ctypes
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
from v4_loader import BscV4StatsSnapshot, DLL_PATH

dll = ctypes.WinDLL(DLL_PATH)

exports = [
    "bsc_v4_install_default",
    "bsc_v4_enable",
    "bsc_v4_disable",
    "bsc_v4_set_flags",
    "bsc_v4_uninstall",
    "bsc_v4_get_last_error",
    "bsc_v4_get_stats",
]
for name in exports:
    assert hasattr(dll, name), f"Missing export: {name}"

dll.bsc_v4_install_default.restype = ctypes.c_int32
dll.bsc_v4_get_last_error.restype = ctypes.c_int32
dll.bsc_v4_set_flags.argtypes = [ctypes.c_uint32]
dll.bsc_v4_set_flags.restype = ctypes.c_int32
dll.bsc_v4_disable.restype = ctypes.c_int32
dll.bsc_v4_enable.restype = ctypes.c_int32
dll.bsc_v4_uninstall.restype = ctypes.c_int32
dll.bsc_v4_get_stats.argtypes = [ctypes.POINTER(BscV4StatsSnapshot)]

# PE fingerprint guard MUST reject python.exe with -1!
rc = dll.bsc_v4_install_default()
err = dll.bsc_v4_get_last_error()
assert rc == -1 and err == -1, f"Expected (-1, -1) on python.exe, got ({rc}, {err})"

# Enable before install must return -100
assert dll.bsc_v4_enable() == -100, "enable before install should return -100"
assert dll.bsc_v4_set_flags(0x1F) == 0, "set_flags(0x1F) should return 0"
assert dll.bsc_v4_disable() == 0, "disable should return 0"
assert dll.bsc_v4_uninstall() == 0, "uninstall when not installed should return 0"

st = BscV4StatsSnapshot()
dll.bsc_v4_get_stats(ctypes.byref(st))
assert ctypes.sizeof(st) == 22 * 8, f"Unexpected stats struct size: {ctypes.sizeof(st)}"
assert all(getattr(st, f) == 0 for f, _ in BscV4StatsSnapshot._fields_), "Initial stats should be all zero"

print(f"[PASS] DLL ABI smoke test passed! All 7 exports verified, PE guard rejected python.exe (rc={rc}), stats={ctypes.sizeof(st)}B.")
