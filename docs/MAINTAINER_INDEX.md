# Maintainer Index — Read This Before History (`v2.0.0`)

This file is the **navigation authority** for the Better Shift Command repository. Its purpose is to keep the active `v2.0.0` Native Shift Engine clearly separated from archived `v1.3.0` CorePath / H4 historical materials.

## 1. Document Authority Order

When documents disagree, use this order (highest authority first):

1. **Runtime / source truth**: [`src/native_shift/bsc_native_shift.cpp`](../src/native_shift/bsc_native_shift.cpp), [`src/native_shift/pack_builder/`](../src/native_shift/pack_builder/better_shift_command_loader.lua), [`VERSION`](../VERSION) (`v2.0.0`), [`PACK_NAME`](../PACK_NAME) (`zzz_better_shift_command_steam.pack`), and [`RELEASE_MANIFEST.json`](../RELEASE_MANIFEST.json).
2. **Active `v2.0.0` architecture, root-cause & build docs**:
   - [`README_FIRST.md`](../README_FIRST.md) & [`README.md`](../README.md)
   - [`BUILD_WINDOWS.md`](../BUILD_WINDOWS.md)
   - [`docs/current/N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md`](current/N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md)
   - [`docs/current/VERSION_CHANGELOG.md`](current/VERSION_CHANGELOG.md)
   - [`docs/current/N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md`](current/N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md)
   - [`docs/current/N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md`](current/N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md)
3. **Product contract & acceptance rules**: [`docs/current/PRODUCT_CONTRACT.md`](current/PRODUCT_CONTRACT.md), [`docs/current/N1_SUCCESS_CRITERIA_AND_STOP_RULES_20261105.md`](current/N1_SUCCESS_CRITERIA_AND_STOP_RULES_20261105.md), [`docs/current/README.md`](current/README.md).
4. **Public changelog**: [`CHANGELOG.md`](../CHANGELOG.md).
5. **Historical `v1.3.0` CorePath & H4 records** (provenance only — do **not** override `v2.0.0`):
   - `docs/ARCHITECTURE_STATUS_20260929.md`, `docs/CURRENT_BUILD_MAP.md`, `docs/OPEN_ISSUES.md`, `docs/ASSUMPTION_LEDGER.md`, `docs/TEST_MATRIX.md`, `docs/DECISION_LOG.md`, `docs/DEVELOPMENT_HISTORY.md`, `src/native_bridge/`, `archive/v1_3_0_corepath/`, `archive/h4_soft_speed_20261009/`.

## 2. Current Active Runtime Baseline (`v2.0.0`)

- **Formal version**: `v2.0.0` (Git tag `v2.0.0`, branch `main`)
- **Canonical Steam pack filename**: `zzz_better_shift_command_steam.pack`
- **Architecture**: Self-contained 6-hook Native Shift Engine (`src/native_shift/`) + ~121-line pure WH3 Lua 5.1 bootstrapper (`package.loadlib` → `luaopen_bsc_native_shift`, float32 host ABI, `GET_MODULE_HANDLE_EX_FLAG_PIN`).
- **Runtime dependencies**: `KERNEL32.dll` + Windows UCRT only (zero MinHook, zero external injector, zero legacy Lua order re-issue).
- **Supported `BuildProfile` table (`kBuildProfiles[]`)**:
  - `wh3-1cc5f0d2-ts6B12164D` (`SHA256 = 1cc5f0d2...`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Cross-build porting tool**: `src/native_shift/tools/port_new_wh3_build.py` (26/26 RVAs + 10/10 struct offsets verified in ~1s).
- **CI workflow**: `.github/workflows/native-shift-v2-ci.yml` (`windows-latest`, MinGW-w64 compile + offline suite + 10-export ABI smoke + PFH5 pack round-trip).
- **Formal status flags**: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = true` | `GAMEPLAY_FIX_PROVEN = false` *(self-contained `.pack` live-verified across 2 consecutive battles; formal paired vanilla-vs-patched PSS quantitative archive pending)*.

## 3. Quick Map: What Each Document Answers

| Document | Use it to answer |
|---|---|
| `docs/current/N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md` | Exact address-backed explanation of why Shift sharp turns crowd, CA's design gap, and how all 6 hooks fix it |
| `BUILD_WINDOWS.md` | How to compile `bsc_native_shift.dll`, run tests, build `zzz_better_shift_command_steam.pack`, and port to a new `Warhammer3.exe` |
| `docs/current/VERSION_CHANGELOG.md` | Milestone-by-milestone native development ledger (`R100` → `v4.1` → `v4.2.3` → `v2.0.0`) |
| `docs/current/N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md` | Full 7-layer sharp-turn RE proof, v4 corner-stall root cause (`m[0]` officer lock), and unified `12.0m` commit fix |
| `docs/current/N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md` | Hook 6 (`0x03022EA8`) 7.0s `Shift ATTACK → EXIT MOVE`, `0x2D1C = 0x0101` melee-FSM exit, and seamless `MOVE → ATTACK` |
| `src/native_shift/README.md` | Production file inventory, `BuildProfile` table, and runtime exports |
| `archive/v1_3_0_corepath/README.md` | Why the legacy `v1.3.0` Lua order-reissue controller was retired and preserved read-only |
| `docs/current/README.md` | Complete chronological index of R1–R102 native reverse-engineering reports |

## 4. Mandatory Maintenance Rules

- Never restore legacy Lua order-reissue (`archive/v1_3_0_corepath/`) alongside `src/native_shift/`.
- Never commit commercial `Warhammer3.exe`, compiled `.dll`/`.exe`/`.pack`, or `__pycache__/` into Git.
- Never publish to Steam Workshop without explicit maintainer approval.
- Keep frozen milestone `milestone/native-shift-v4.1-1cc5f0d2` / tag `bsc-native-v4.1-1cc5f0d2` and archived H4 baseline (`archive/h4_soft_speed_20261009/`) untouched.
- When updating `kBuildProfiles[]` for a new WH3 patch, always run `port_new_wh3_build.py` (confirm `10/10` struct offsets match), run `test_offline.exe`, `verify_dll_exports.py`, and `build_native_pack.py`, and record the new profile in `docs/current/VERSION_CHANGELOG.md` and `RELEASE_MANIFEST.json`.
