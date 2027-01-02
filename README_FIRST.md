# READ THIS FIRST — Better Shift Command v2.0.0

**Formal project version:** `v2.0.0`  
**Canonical Steam pack filename:** `zzz_better_shift_command_steam.pack`

## Architecture Transition (`v1.3.0` → `v2.0.0`)

`v2.0.0` replaces the legacy `v1.3.0` CorePath 16-hook bridge + Lua order-reissue controller with a **self-contained 6-hook Native Shift Engine** ([`src/native_shift/`](src/native_shift/README.md)):

- **No legacy Lua controller**: The `v1.3.0` active Lua reissue scripts (`src/better_shift_command.lua`, `source/better_shift_command.lua`, `r1_v3_*.lua`) have been archived under [`archive/v1_3_0_corepath/`](archive/v1_3_0_corepath/README.md) to eliminate dual-writer order conflicts and `MOVE → ATTACK` regressions.
- **No external injector / no MinHook dependency**: The built `zzz_better_shift_command_steam.pack` embeds a stripped static x64 DLL (`bsc_native_shift.dll`, imports only `KERNEL32.dll` + Windows UCRT) plus a ~121-line pure Lua bootstrapper (`script\battle\mod\better_shift_command.lua`) that materializes the DLL once and loads `luaopen_bsc_native_shift` directly via WH3's native `package.loadlib` (float32 Lua 5.1 host ABI).
- **Multi-version `BuildProfile` table (`kBuildProfiles[]`)**: All 26 `Warhammer3.exe` RVAs are stored per-build and matched at runtime via `(TimeDateStamp, SizeOfImage)` + exact 6-prologue verification. Unsupported game versions refuse cleanly (`rc < 0`) without patching memory.
- **Automated cross-build porting**: [`src/native_shift/tools/port_new_wh3_build.py`](src/native_shift/tools/port_new_wh3_build.py) locates all 26/26 RVAs and verifies 10/10 critical struct offsets from any new `Warhammer3.exe` in ~1 second.

## Current Runtime Identity

- **Formal version**: `v2.0.0`
- **Active `BuildProfile` ID**: `wh3-1cc5f0d2-ts6B12164D`
- **Target `Warhammer3.exe`**: `SHA256 = 1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e` (`TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Native hooks**: 6 reversible x64 hooks (5 sharp-turn hooks from frozen `v4.1` + Hook 6 `order_queue_ticker` for 7.0s `Shift ATTACK → EXIT MOVE` and seamless `Shift MOVE → ATTACK`)
- **Formal status flags**: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = true` | `GAMEPLAY_FIX_PROVEN = false` *(self-contained `.pack` verified live across 2 consecutive battles; formal paired vanilla-vs-patched PSS comparison archive pending)*

## Maintainer Reading Order

1. `README_FIRST.md` (this file)
2. `README.md`
3. `docs/MAINTAINER_INDEX.md`
4. `BUILD_WINDOWS.md`
5. `docs/current/N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md`
6. `src/native_shift/README.md`
7. `docs/current/VERSION_CHANGELOG.md`
8. `docs/current/N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md` & `docs/current/N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md`
9. `docs/current/PRODUCT_CONTRACT.md` & `docs/current/N1_SUCCESS_CRITERIA_AND_STOP_RULES_20261105.md`
10. `CHANGELOG.md`

Historical `v1.3.0` CorePath documents (`docs/ARCHITECTURE_STATUS_20260929.md`, `src/native_bridge/`, `archive/v1_3_0_corepath/`, `archive/h4_soft_speed_20261009/`) remain preserved for provenance and do not override `v2.0.0` runtime files.
