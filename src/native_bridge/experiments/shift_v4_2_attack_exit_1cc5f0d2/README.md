# BSC Native Shift Fix v4.2 — Method 1 Sharp-Turn Fix + Native `Shift ATTACK → EXIT MOVE (7.0s)`

Feature-branch implementation extending the frozen **BSC v4.1** sharp-turn baseline (`milestone/native-shift-v4.1-1cc5f0d2`) with **P2: Native `Shift ATTACK → EXIT MOVE` (7.0s verified melee pull-out / 拉冲)** on **Total War: WARHAMMER III** (`Warhammer3.exe`).

> **Scope & Safety:** Source code, standalone offline tests, and explicit opt-in controller only. No commercial `Warhammer3.exe`, third-party DLL, or precompiled binary is committed here. Does not patch on `DllMain`; requires explicit C ABI call and validates PE fingerprint + exact machine-code prologues for all 6 hooks before modifying any byte.

## Target Binary Fingerprint (Exact Guard)

- **File**: `Warhammer3.exe` (PE32+ AMD64)
- **SHA256**: `1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e`
- **ImageBase**: `0x140000000`
- **TimeDateStamp**: `0x6B12164D`
- **SizeOfImage**: `0x0FCEF000`

If any PE field or any of the 6 target prologues differs, `bsc_v4_install_default()` refuses cleanly (`rc < 0`) without touching memory.

## Architecture (6 Reversible Native Hooks)

Hooks 1–5 are inherited verbatim from frozen **v4.1** (`0ec6e03`). **Hook 6** adds native P2 `Shift ATTACK → EXIT MOVE` without any Lua shadow queue or order re-issue:

| Hook | RVA | Prologue | Function Role | Behavior |
|---|---|---|---|---|
| Hook 1 | `0x030BCB18` | 15B | Corridor slot engine (Layer 3) | Cuts backtracking across `>70°` bends/wedges, emits unclamped parallel ranks on stack copy (`+0x58/+0x64 = 0`), `rem_off==0` guard & siege wall rollback. |
| Hook 2 | `0x0328F664` | 18B | Group dispatch (Layer 2/3) | Unified `12.0m` corner-commit state machine + native full uncrossing `slot_reassign(param_2=1)` once per sharp bend (zero corner stall). |
| Hook 3 | `0x032745F4` | 17B | Task cursor pre-update (Layer 2) | Active non-detached front-rank `p25` cursor + unified `12.0m` parallel hairpin-jump guard. |
| Hook 4 | `0x03272988` | 16B | Segment lookup (Layer 4) | Skips Stage-1 pullback across `>70°` bends / backward slots while preserving special navmesh & `<=45°` turns. |
| Hook 5 | `0x02F4B56C` | 16B | Route slice evaluation (Layer 1/3) | Honors pre-corner hold and skips `>70°` zero-radius wedges with `0.35x` carry-forward. |
| **Hook 6** | **`0x03022EA8`** | **15B** | **`order_queue_ticker` (10 Hz Battle Clock)** | Tracks genuine physical weapon-reach contact against the exact `AttackOrder->target_root` via `Group + 0xCF0` (`+0xD04/+0xD08`, rebuilt every `100 ms` tick — zero `melee=true` lag, zero chase time). Strictly scoped by `(UnitRoot, order_serial)` so manual RMB cancels instantly and 2nd charges start at `0 ms`. At `7000 ms` (configurable via `bsc_v4_set_attack_exit_ms`) with a queued `MoveOrder` immediately next (single pass, **no auto-looping**), executes CA's native 3-step SC5 teardown (`arena_clear → group_stop_reset → group_member_stop`) and marks `AttackOrder` complete so CA natively pops to the queued `MoveOrder` while preserving any further Shift waypoints. |

## Runtime C ABI Exports (8 Total)

- `bsc_v4_install_default()` — PE + 6-prologue guard + thread-safe suspend/patch/resume
- `bsc_v4_enable()` / `bsc_v4_disable()` — instant hot toggle (zero unpatching)
- `bsc_v4_set_flags(uint32_t mask)` — bit 0=L3, bit 1=L2 reassign, bit 2=L2 cursor, bit 3=L4, bit 4=L1 wedge-skip, **bit 5=L6 Attack→Exit 7s** (default `0x3F`)
- `bsc_v4_set_attack_exit_ms(uint32_t ms)` — runtime engagement threshold in `[500, 30000]` ms (default `7000`)
- `bsc_v4_uninstall()` — byte-exact restoration of all 6 target prologues
- `bsc_v4_get_last_error()` / `bsc_v4_get_stats(BscV4StatsSnapshot*)` — 26-field (`208 B`) telemetry snapshot

## Build & Offline Verification (MinGW-w64 / GCC x64)

```powershell
# Compile standalone static DLL (imports ONLY KERNEL32.dll + Windows UCRT)
g++ -shared -O2 -std=c++17 -Wall -Wextra -Werror -static bsc_shift_fix_v4_2.cpp -o bsc_shift_fix_v4_2_1cc5f0d2.dll

# Compile & run standalone offline test suite (239 checks with target EXE; skips Test 1 if EXE absent)
g++ -O2 -std=c++17 -Wall -Wextra -Werror -static test_offline_v4_2.cpp -o test_offline_v4_2.exe
.\test_offline_v4_2.exe

# Run DLL ABI & PE fingerprint refusal smoke test (loads in python.exe, expects rc = -1)
$env:BSC_V4_DLL_PATH = (Resolve-Path .\bsc_shift_fix_v4_2_1cc5f0d2.dll)
python .\verify_dll_exports_v4_2.py
```

## Verified Digests (v4.2 Prototype — Pre-Live-Test)

- `bsc_shift_fix_v4_2.cpp` SHA256: `11BBAB260CE1CFCDFB18DECC4FD78AECA226D1187FD98A405665773A06C86BF8`
- Reference compiled `bsc_shift_fix_v4_2_1cc5f0d2.dll` (kept offline on D: drive, not tracked in Git) SHA256: `A103EDF7BE42922EAD2760B8AA2CBFE57C0E2E081CB1761F0BB343AA3DB6C723`
- Offline verification: `239 / 239` checks PASS (including all 6 prologues byte-exact against `Warhammer3.exe`, all 10 Hook 6 anti-pitfall scenarios, and `28.1M` concurrent calls across 10 multi-threaded hot install/disable/enable/uninstall cycles) + ABI smoke PASS.
- Live gameplay verification: **PENDING** (`GAMEPLAY_FIX_PROVEN = false`).
