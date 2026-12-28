# BSC Native Shift Fix v4.2 — Method 1 Sharp-Turn Fix + Native `Shift ATTACK → EXIT MOVE (7.0s)`

Feature-branch implementation extending the frozen **BSC v4.1** sharp-turn baseline (`milestone/native-shift-v4.1-1cc5f0d2`) with **P2: Native `Shift ATTACK → EXIT MOVE` (7.0s verified melee pull-out / 拉冲)** on **Total War: WARHAMMER III** (`Warhammer3.exe`).

> **Scope & Safety:** Source code, standalone offline tests, and explicit opt-in controller only. No commercial `Warhammer3.exe`, third-party DLL, or precompiled binary is committed here. Does not patch on `DllMain`; requires explicit C ABI call and validates PE fingerprint + exact machine-code prologues for all 6 hooks before modifying any byte.

## Multi-Version `BuildProfile` Table & Automated Cross-Build Porting

All 26 `Warhammer3.exe` RVAs (6 hook targets, 4 `seg_lookup` return sites, 16 CA helper/VTable/clock symbols) live in **`kBuildProfiles[]`** inside `bsc_shift_fix_v4_2.cpp`, matched dynamically at runtime via `(TimeDateStamp, SizeOfImage)` + exact 6-prologue verification.

### Supported Build Profiles (`kBuildProfiles[]`)

| Profile ID | Target `Warhammer3.exe` SHA256 | `TimeDateStamp` | `SizeOfImage` | Status |
|---|---|---|---|---|
| `wh3-1cc5f0d2-ts6B12164D` | `1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e` | `0x6B12164D` | `0x0FCEF000` | Verified offline + live (2-battle `.pack` auto-load) |

If `Warhammer3.exe` updates to a build not yet listed in `kBuildProfiles[]`, `bsc_v4_install_default()` refuses cleanly (`rc < 0`) without touching memory, and you can generate the next `BuildProfile` entry in ~1 second:

```powershell
python .\tools\port_new_wh3_build.py "D:\path\to\Warhammer3.exe"
```

The porter scans `.text` using 15 unique masked AOB signatures + call-graph / RIP-relative decoding (independent of Denuvo section names such as `.tls$` / `.arch`) to resolve all **26/26 RVAs** and directly verify **10/10 critical struct offsets** from machine code (failing loudly if any CA struct layout shifts). Self-tested on `1cc5f0d2`: **26/26 RVAs bit-for-bit identical, 10/10 struct offsets verified**.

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

## Runtime Exports (10 Total: 9 C ABI + 1 WH3 Lua 5.1 C-Module)

- `luaopen_bsc_native_shift(lua_State*)` — Native WH3 float32 Lua 5.1 entry (`package.loadlib(".\\bsc_native_shift.dll", "luaopen_bsc_native_shift")`), dynamically binds host `lua_*` symbols from `Warhammer3.exe`, exposes `profile()`/`install()`/`enable()`/`disable()`/`set_flags()`/`set_attack_exit_ms()`/`stats()`/`last_error()`/`version()`, and pins DLL via `GET_MODULE_HANDLE_EX_FLAG_PIN` so consecutive battles never unload active trampolines.
- `bsc_v4_install_default()` — `kBuildProfiles[]` PE match + 6-prologue guard + thread-safe suspend/patch/resume (idempotent across battles; flushes per-unit caches on re-entry)
- `bsc_v4_enable()` / `bsc_v4_disable()` — instant hot toggle (zero unpatching)
- `bsc_v4_set_flags(uint32_t mask)` — bit 0=L3, bit 1=L2 reassign, bit 2=L2 cursor, bit 3=L4, bit 4=L1 wedge-skip, **bit 5=L6 Attack→Exit 7s**, **bit 6=L6 Seamless Move→Attack handoff** (default `0x7F`)
- `bsc_v4_set_attack_exit_ms(uint32_t ms)` — runtime engagement threshold in `[500, 30000]` ms (default `7000`)
- `bsc_v4_uninstall()` — byte-exact restoration of all 6 target prologues
- `bsc_v4_get_last_error()` / `bsc_v4_get_active_profile()` / `bsc_v4_get_stats(BscV4StatsSnapshot*)` — error/profile string + 27-field (`216 B`) telemetry snapshot

## Build, Verify & Self-Contained `.pack` Packaging (MinGW-w64 / GCC x64)

```powershell
# 1. Compile standalone stripped static DLL (~228 KB, imports ONLY KERNEL32.dll + Windows UCRT)
g++ -shared -O2 -s -std=c++17 -Wall -Wextra -Werror -static bsc_shift_fix_v4_2.cpp -o bsc_native_shift.dll

# 2. Compile & run standalone offline test suite (257 checks with target EXE; skips Test 1 if EXE absent)
g++ -O2 -std=c++17 -Wall -Wextra -Werror -static test_offline_v4_2.cpp -o test_offline_v4_2.exe
.\test_offline_v4_2.exe

# 3. Run DLL ABI & PE fingerprint refusal smoke test (loads in python.exe, verifies all 10 exports, expects rc = -1)
python .\verify_dll_exports_v4_2.py .\bsc_native_shift.dll

# 4. Build & round-trip verify self-contained Steam PFH5 .pack (zero MinHook, zero legacy Lua reissue!)
python .\pack_builder\build_native_pack.py .\bsc_native_shift.dll .\zzz_better_shift_command_steam.pack

# 5. (Future WH3 updates) Auto-locate all 26 RVAs + verify 10 struct offsets for a new Warhammer3.exe
python .\tools\port_new_wh3_build.py "D:\path\to\Warhammer3.exe"
```

## Verified Digests (`v2.0.0` / `v4.2.3` with `BuildProfile` Multi-Version Table)

- `bsc_shift_fix_v4_2.cpp` SHA256: `FEBAB2E18846D36B7D1A7F418B67EE7B650A150B1D67C57DA78E12A34184C638`
- `tools/port_new_wh3_build.py` SHA256: `755A68B324BCEC7E0E148A45C2A3AF500DD68FEB250BFEF3842137A50D277B60`
- Reference compiled `bsc_native_shift.dll` (`227,840 B`, offline only, not tracked in Git) SHA256: `642F9D770BF0CC149689EAE3AD7518EE2CF4CA7BE39BFE5CFEB6548EDE1D948E`
- Reference self-contained `zzz_better_shift_command_steam.pack` (`916,194 B`, offline only) SHA256: `2F6FA66B6F9916D469AEB223438B6BB707210730F2A3B9F13CDA8CCD52D27B77`
- Offline verification: `257 / 257` checks PASS (`BuildProfile` lookup + all 6 prologues byte-exact against `Warhammer3.exe`, all 11 Hook 6 scenarios, `33.7M+` concurrent MT calls) + 10-export ABI smoke PASS + PFH5 pack round-trip PASS + `port_new_wh3_build.py` `26/26` RVAs & `10/10` struct offsets PASS.
- Live verification: Self-contained `zzz_better_shift_command_steam.pack` dropped directly into `Total War WARHAMMER III\data\` auto-materialized `bsc_native_shift.dll` and activated cleanly across **2 consecutive live battles** (`bsc_native_shift_boot.log`: `ACTIVE version=2.0.0-native-1cc5f0d2 rc=0 (6 native hooks enabled)` x2; user confirmed **"自动加载了，效果挺好的。"**).
