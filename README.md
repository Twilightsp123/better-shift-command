# Better Shift Command v2.0.0

Native Shift-queue movement & melee pull-out fix for **Total War: WARHAMMER III** (Windows x64).

## Stable Project Identity

- **Formal version**: `v2.0.0`
- **Canonical Steam pack filename**: `zzz_better_shift_command_steam.pack`
- **Platform**: Windows x64 (`MinGW-w64 / GCC x64`, zero external MinHook/proxy DLL dependency)
- **Active Architecture**: 6 reversible native x64 hooks in [`src/native_shift/bsc_native_shift.cpp`](src/native_shift/bsc_native_shift.cpp) + self-contained ~121-line WH3 Lua 5.1 bootstrap loader (`package.loadlib` → `luaopen_bsc_native_shift`). **Zero legacy Lua order re-issue, zero shadow command queue.**

## What v2.0.0 Fixes

1. **Sharp-Turn Shift Crowding & Corner Stall (Hooks 1–5)**:
   - Skips CA's zero-radius `>70°` Shift wedge collapse, extrapolates unclamped parallel ranks with siege-wall rollback, commits corners cleanly at `12.0m`, and invokes CA's native `slot_reassign(param_2=1)` once per sharp bend so rear ranks cleanly become the new front ranks (matching ordinary RMB 180° turns).
   - Preserves `0°–45°` smooth curving turns, ordinary RMB, airborne units (`UnitRoot + 0x154 != 0`), and special navmesh (`+0x88/+0x94 != 0`).
2. **Native `Shift ATTACK → EXIT MOVE` (7.0s Single-Pass Pull-Out, Hook 6)**:
   - Measures true physical weapon-reach contact via `Group + 0xCF0` on the 10 Hz battle clock (`0x03D0F288`), strictly isolated per `(UnitRoot, order_serial, target_root)` — manual RMB cancels immediately and no auto-looping occurs.
   - At `7.0s` (configurable via `bsc_v4_set_attack_exit_ms`), executes CA's native 3-step teardown (`arena_clear → group_stop_reset → group_member_stop`) + `queue_ctx + 0x2D1C = 0x0101` (`NewPlayerOrder 0x1F58`) so CA cleanly pops to the queued `MoveOrder`.
3. **Seamless `Shift MOVE → ATTACK` Momentum Handoff (Hook 6)**:
   - Eliminates vanilla's 2–4s pre-attack brake-and-reform stall (`AttackOrder->vt[0x38] == 0`) by handing off smoothly at `clamp(speed * 1.35s, 7m, 13m)` without stopping soldiers.
4. **Multi-Version `BuildProfile` Table & Automated Cross-Build Porter**:
   - All 26 `Warhammer3.exe` RVAs live in `kBuildProfiles[]` inside [`src/native_shift/bsc_native_shift.cpp`](src/native_shift/bsc_native_shift.cpp), guarded by `(TimeDateStamp, SizeOfImage)` + exact 6-prologue byte verification.
   - Supported profile: `wh3-1cc5f0d2-ts6B12164D` (`SHA256 = 1cc5f0d2...`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`).
   - When `Warhammer3.exe` updates, run `python src/native_shift/tools/port_new_wh3_build.py <Warhammer3.exe>` to locate all 26/26 RVAs and verify 10/10 struct offsets in ~1 second.

## Verification & Honest Status Flags

- **Offline**: `257/257` unit/simulation/MT stress checks PASS (`33.7M+` concurrent calls, all 6 prologues byte-exact against `Warhammer3.exe`) + 10-export DLL ABI smoke PASS (`KERNEL32.dll` + Windows UCRT only) + PFH5 `.pack` round-trip verification PASS + `port_new_wh3_build.py` `26/26` RVAs & `10/10` offsets PASS.
- **Live**: Self-contained `zzz_better_shift_command_steam.pack` dropped directly into `Total War WARHAMMER III\data\` auto-materialized `bsc_native_shift.dll` and ran cleanly across **2 consecutive battles** (`bsc_native_shift_boot.log`: `ACTIVE version=2.0.0-native-1cc5f0d2 rc=0` x2).
- **Formal Status Flags**: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = true` | `GAMEPLAY_FIX_PROVEN = false` *(live `.pack` qualitatively confirmed by user; formal paired vanilla-vs-patched PSS archive pending)*.

## Repository Layout

- `src/native_shift/` — Canonical `v2.0.0` Native Shift C++ source (`BuildProfile[]`), offline test suite, ABI verifier, PFH5 `.pack` builder, and cross-build auto-porter.
- `docs/current/` — Authoritative R1–R102 research reports, final root-cause & architecture summary ([`N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md`](docs/current/N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md)), product contract, success criteria, and native version changelog ([`VERSION_CHANGELOG.md`](docs/current/VERSION_CHANGELOG.md)).
- `docs/MAINTAINER_INDEX.md` — Document authority hierarchy and maintenance checklist.
- `archive/v1_3_0_corepath/` — Retired `v1.3.0` Lua order-reissue controller archived cleanly to prevent dual-writer conflicts.
- `archive/h4_soft_speed_20261009/` — Frozen historical H4 archive (untouched).

Start with [`README_FIRST.md`](README_FIRST.md) and [`BUILD_WINDOWS.md`](BUILD_WINDOWS.md).
