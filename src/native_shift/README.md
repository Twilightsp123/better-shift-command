# BSC Native Shift Engine (`v2.0.0`)

Canonical `v2.0.0` production source for **Better Shift Command** on **Total War: WARHAMMER III** (Windows x64).

## Files

- `bsc_native_shift.cpp` — Self-contained 6-hook x64 native engine + multi-version `kBuildProfiles[]` table + WH3 float32 Lua 5.1 C-module (`luaopen_bsc_native_shift`, 10 exports total). Zero MinHook dependency; imports only `KERNEL32.dll` + Windows UCRT.
- `test_offline.cpp` — Standalone offline unit, geometry, state-machine, and 4-thread concurrency stress test suite (`257` checks with `Warhammer3.exe`; skips Test 1 cleanly on EXE-free CI runners).
- `verify_dll_exports.py` — Loads compiled `bsc_native_shift.dll` inside `python.exe`, verifies all 10 undecorated exports (including `bsc_v4_get_active_profile()` and `luaopen_bsc_native_shift`), validates `216 B` stats layout, and confirms PE guard refuses non-WH3 hosts (`rc = -1`).
- `pack_builder/better_shift_command_loader.lua` — Pure ~121-line WH3 battle Lua bootstrapper (materializes `bsc_native_shift.dll` only if missing or SHA256-mismatched, loads `luaopen_bsc_native_shift` via `package.loadlib`, zero legacy Lua order reissue).
- `pack_builder/build_native_pack.py` — Deterministic PFH5 Mod `.pack` builder & round-trip verifier producing `zzz_better_shift_command_steam.pack`.
- `tools/port_new_wh3_build.py` — Automated cross-version RVA & struct-offset porter. Scans `.text` via 15 unique masked AOBs + call-graph/RIP-relative decoding (section-name-agnostic) to locate all **26/26 RVAs** and verify **10/10 critical struct offsets** in ~1 second.
- `v4_2_loader.py` — Optional diagnostic/development manual injector and live telemetry snapshot reader.

## Multi-Version `BuildProfile` Table (`kBuildProfiles[]`)

| Profile ID | Target `Warhammer3.exe` SHA256 | `TimeDateStamp` | `SizeOfImage` | Status |
|---|---|---|---|---|
| `wh3-1cc5f0d2-ts6B12164D` | `1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e` | `0x6B12164D` | `0x0FCEF000` | Verified offline (`257/257`) + live 2-battle `.pack` auto-load |

See [`BUILD_WINDOWS.md`](../../BUILD_WINDOWS.md) for full build, test, packaging, and cross-version porting commands.
