"""Offline DLL ABI & version-guard smoke test for BSC v4.2 (loads DLL in python.exe — zero game access)."""
import ctypes
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from v4_2_loader import BscV4StatsSnapshot

DLL_PATH = os.path.abspath(
    sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "bsc_shift_fix_v4_2_1cc5f0d2.dll")
)
dll = ctypes.WinDLL(DLL_PATH)

exports = [
    "bsc_v4_install_default",
    "bsc_v4_get_active_profile",
    "bsc_v4_enable",
    "bsc_v4_disable",
    "bsc_v4_set_flags",
    "bsc_v4_set_attack_exit_ms",
    "bsc_v4_uninstall",
    "bsc_v4_get_last_error",
    "bsc_v4_get_stats",
    "luaopen_bsc_native_shift",
]
for name in exports:
    assert hasattr(dll, name), f"Missing export: {name}"

dll.bsc_v4_install_default.restype = ctypes.c_int32
dll.bsc_v4_get_last_error.restype = ctypes.c_int32
dll.bsc_v4_set_flags.argtypes = [ctypes.c_uint32]
dll.bsc_v4_set_flags.restype = ctypes.c_int32
dll.bsc_v4_set_attack_exit_ms.argtypes = [ctypes.c_uint32]
dll.bsc_v4_set_attack_exit_ms.restype = ctypes.c_int32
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
assert dll.bsc_v4_set_flags(0x7F) == 0, "set_flags(0x7F) should return 0"
assert dll.bsc_v4_set_attack_exit_ms(499) == -1, "hold_ms < 500 must be rejected"
assert dll.bsc_v4_set_attack_exit_ms(30001) == -1, "hold_ms > 30000 must be rejected"
assert dll.bsc_v4_set_attack_exit_ms(7000) == 0, "hold_ms == 7000 should return 0"
assert dll.bsc_v4_disable() == 0, "disable should return 0"
assert dll.bsc_v4_uninstall() == 0, "uninstall when not installed should return 0"

dll.bsc_v4_get_active_profile.restype = ctypes.c_char_p
assert dll.bsc_v4_get_active_profile() == b"none", "active profile before install must be 'none'"

# luaopen_bsc_native_shift(nullptr) must return 0 cleanly without crashing
dll.luaopen_bsc_native_shift.argtypes = [ctypes.c_void_p]
dll.luaopen_bsc_native_shift.restype = ctypes.c_int32
assert dll.luaopen_bsc_native_shift(None) == 0, "luaopen_bsc_native_shift(NULL) should return 0"

st = BscV4StatsSnapshot()
dll.bsc_v4_get_stats(ctypes.byref(st))
assert ctypes.sizeof(st) == 27 * 8, f"Unexpected stats struct size: {ctypes.sizeof(st)}"
assert all(getattr(st, f) == 0 for f, _ in BscV4StatsSnapshot._fields_), "Initial stats should be all zero"

print(f"[PASS] DLL v4.2 ABI smoke test passed! All 10 exports verified (incl. BuildProfile + luaopen_bsc_native_shift), PE guard rejected python.exe (rc={rc}), stats={ctypes.sizeof(st)}B.")
