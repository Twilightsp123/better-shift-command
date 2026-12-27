# BSC Native Shift Fix v4.1 — Method 1 + Unified 12m Corner-Commit

Frozen milestone implementation of the native Windows x64 `Shift + RMB` sharp-turn coordination patch for **Total War: WARHAMMER III** (`Warhammer3.exe`).

> **Scope & Safety:** Source code, standalone offline tests, and explicit opt-in controller only. No commercial `Warhammer3.exe`, third-party DLL, or precompiled binary is committed here. Does not patch on `DllMain`; requires explicit C ABI call and validates PE fingerprint + exact machine-code prologues before touching any byte.

## Target Binary Fingerprint (Exact Guard)

- **File**: `Warhammer3.exe` (PE32+ AMD64)
- **SHA256**: `1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e`
- **ImageBase**: `0x140000000`
- **TimeDateStamp**: `0x6B12164D`
- **SizeOfImage**: `0x0FCEF000`

If any field or any of the 5 target prologues differs, `bsc_v4_install_default()` refuses cleanly without modifying memory.

## Architecture (5 Reversible Native Hooks)

All 5 hooks preserve vanilla `0°–45°` wheeling, straight `MOVE`, ordinary RMB `MOVE`, `Shift MOVE -> ATTACK`, special navmesh (siege walls/gates/ramps), and flying/airborne units (`UnitRoot + 0x154 != 0`).

| Hook | RVA | Function Role | v4.1 Behavior |
|---|---|---|---|
| Hook 1 | `0x030BCB18` | Corridor slot engine (Layer 3) | Cuts backtracking across `>70°` bends/wedges, extrapolates unclamped parallel ranks on a stack-local `seg_geom` copy (`+0x58/+0x64 = 0`), with `rem_off==0` guard and siege wall-hit rollback (`>25%` invalid slots). |
| Hook 2 | `0x0328F664` | Group dispatch (Layer 2/3) | **v4.1 Unified `12.0m` Corner-Commit State Machine**: while `>12m` from a `>70°` corner, anchors lookahead at `(last_pre_q, 1.0)` so units charge cleanly to the corner; at `<=12m`, advances `task->cursor` directly onto `(next_q, 0.0)`, invokes CA's native full uncrossing (`slot_reassign(param_2=1)`) at `la_pair[0]` down `next_q`, and upgrades `force_flag=1` (eliminating the `2–3s` corner stall caused by unswappable officer `m[0]`). |
| Hook 3 | `0x032745F4` | Task cursor pre-update (Layer 2) | Uses `p25` active non-detached front-rank cursor (immune to stuck `m[0]`) plus unified `12.0m` parallel hairpin-jump guard. |
| Hook 4 | `0x03272988` | Segment lookup (Layer 4) | Skips Stage-1 pullback across `>70°` bends or backward slots while preserving special navmesh and `<=45°` turns. |
| Hook 5 | `0x02F4B56C` | Route slice evaluation (Layer 1/3) | Honors `tl_hold_corner_seg` (`>12m` pre-corner hold) and skips `>70°` zero-radius wedges onto the next straight Quad with `0.35x` carry-forward. |

## Build & Offline Verification (MinGW-w64 / GCC x64)

```powershell
# Compile standalone static DLL (imports ONLY KERNEL32.dll + Windows UCRT)
g++ -shared -O2 -std=c++17 -Wall -Wextra -Werror -static bsc_shift_fix_v4.cpp -o bsc_shift_fix_v4_1_1cc5f0d2.dll

# Compile & run standalone offline test suite (183 checks with target EXE; skips Test 1 if EXE absent)
g++ -O2 -std=c++17 -Wall -Wextra -Werror -static test_offline_v4.cpp -o test_offline_v4.exe
.\test_offline_v4.exe

# Run DLL ABI & PE fingerprint refusal smoke test (loads in python.exe, expects rc = -1)
$env:BSC_V4_DLL_PATH = (Resolve-Path .\bsc_shift_fix_v4_1_1cc5f0d2.dll)
python .\verify_dll_exports.py
```

## Verified Frozen Artifact Digests (v4.1)

- `bsc_shift_fix_v4.cpp` SHA256: `1449B77DD1B4CF56B72997B72F703312AF6A23EA771BAF09D975E7F8C7ADAF66`
- Reference compiled `bsc_shift_fix_v4_1_1cc5f0d2.dll` (kept offline, not tracked in Git) SHA256: `D27F3A4AD2FF83DAFC1DCC188B8785E4B404335E9F3F6DBA8EB8E370AB5BCB8E`
- Offline verification: `183 / 183` checks PASS (including 52.8M concurrent calls across 10 multi-threaded hot install/disable/enable/uninstall cycles) + ABI smoke PASS.
