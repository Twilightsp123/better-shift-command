# Better Shift Command v2.0.0 — Final Root-Cause Postmortem & Native Architecture Summary

- **Formal Release**: `v2.0.0` (`main`, tag `v2.0.0`)
- **Primary Verified Target**: `Warhammer3.exe` (`wh3-1cc5f0d2-ts6B12164D`, `SHA256 = 1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e`, `ImageBase = 0x140000000`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Canonical Production Source**: [`src/native_shift/bsc_native_shift.cpp`](../../src/native_shift/bsc_native_shift.cpp)
- **Cross-Build Porter**: [`src/native_shift/tools/port_new_wh3_build.py`](../../src/native_shift/tools/port_new_wh3_build.py)
- **Honest Status Flags**: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = true` | `GAMEPLAY_FIX_PROVEN = false` *(self-contained `.pack` live-verified across 2 consecutive battles by user; formal paired vanilla-vs-patched PSS quantitative archive remains optional future work)*

---

## 1. Executive Summary: Why Shift Sharp Turns Crowd & Did CA Consider This?

**Short answer**: Yes — Creative Assembly designed **both** smooth 180° uncrossing (for single RMB) **and** continuous curve splicing (for Shift queues). The bug sits at their **unhandled intersection**: CA assumed every Shift-appended corner is a gentle arc (`0°–45°`), unconditionally passing `param_6 = 1` to bypass native rank-uncrossing (`slot_reassign`), while splicing a zero-radius fan wedge and backtracking rear ranks across the bend. When a player draws a sharp Shift bend (`>70°–180°`), five native layers compound into severe intra-unit crossing and crowding.

---

## 2. Exact Native Root Cause (`Warhammer3.exe` `1cc5f0d2`)

Full-binary Ghidra reverse engineering + cross-reference auditing confirmed **only ONE formation movement execution pipeline** exists in `Warhammer3.exe`.

### 2.1 Top-Level Bifurcation: Single RMB 180° vs. Shift 180°

1. **Shift Queue Splice (`0x143023E34`)**: When `queue_count > 1` and the next waypoint is `> 30m` away (`_UNK_14394B4E0 = 900.0`), CA invokes `next_slot->vt[0x48]` (`0x143020364`), writing Leg 2 into the **same `Route*`** (`Route + 0x120`, `Route->state = 1`).
2. **Wedge Insertion & Finalize (`0x142F6BBEC` → `0x142F6CBCC` → `0x142F6C9AC`)**:
   - `0x142F6CBCC` (`route_splice`) inserts a **zero-inner-radius hinge fan (`Wedge`, `RouteSegment + 0x18 == 1/2`)** between the incoming and outgoing straight `Quad` (`type == 0`) segments.
   - `0x142F6C9AC(..., param_6)` then bifurcates:

| Player Input | `0x142F6C9AC` `param_6` | `Route + 0x1A0` | Calls `slot_reassign` (`0x1430B556C`, `param_2=1`)? | Result |
|---|---:|---|---|---|
| **Single RMB 180°** | `0` | **Set to `1`** | **Yes** — rear ranks seamlessly become new front ranks | Smooth, zero rank crossing |
| **Shift-Appended `>70°–180°`** | `1` | **Skipped (`0`)** | **Never** — soldiers stay bound to old slot indices | Former front rank forces through rear ranks to reach the new front |

### 2.2 Four Cascading Geometric & State-Machine Amplifiers

1. **Layer 1 — Zero-Radius Fan Apex Collapse (`route_eval`, `0x142F4B56C`)**:
   - On `0°–45°` gentle bends, the `Wedge` produces natural progressive wheeling.
   - On `>70°–180°` sharp bends, inner-pivot spacing collapses toward `0` while all rank tangents converge on the hinge apex.
2. **Layer 3 — Corridor Backtracking Fold (`corridor_slot_engine`, `0x1430BCB18`)**:
   - When placing rear ranks, `0x1430BCB18` walks backwards along `RouteSegment + 0x08` (`prev`). Across a hairpin bend, front ranks face the new outgoing direction while rear ranks are laid backward along the incoming leg and collapsed wedge — **folding front and rear target slots directly on top of one another**.
   - Confirmed in live PSS (`test_v3`): `48-cav` collapsed to `1.7m` pancake depth, `0.36m` minimum spacing, `51` opposing-direction slot crossings.
3. **Layer 4 — Stage-1 Exit-Edge Pullback (`seg_lookup`, `0x143272988`)**:
   - Called from 4 sites in `group_dispatch` (`0x14328FC9D`, `0x14328FCDB`, `0x143290002`, `0x14329003D`). When a soldier's target appears behind or across the corner, Stage-1 pulls members back onto the old segment's exit edge, stacking half the unit at the corner while the other half turns.
4. **Layer 2 — Hairpin Cursor Teleport & Officer Lock (`task_pre2`, `0x1432745F4` + `slot_matcher`, `0x1430A9D90`)**:
   - `0x142F48B28` projects the unit cursor (`MoveTask + 0x60`) onto parallel return legs prematurely (often 15–20m before the corner).
   - Independently, CA's `slot_matcher` (`0x1430A9D90`) excludes officers/standard-bearers (`m[0]`, `FUN_1430E3B88 != 0`) from rank swapping. After a 180° uncrossing, `m[0]` must traverse 30–46m across the formation; if `group_dispatch` (`0x14328F664`) falls back to waiting for `dist(m[0], slot[0]) < 0.25 * lookahead`, the whole unit stalls for 2–3s at the corner (solved in `v4.1` via the unified `12.0m` corner-commit state machine).

---

## 3. Native `Shift ATTACK → EXIT MOVE` (7.0s) & Seamless `Shift MOVE → ATTACK` (Hook 6)

Hook 6 (`order_queue_ticker`, `RVA 0x03022EA8`, 15B) solves two separate vanilla limitations without any Lua shadow queue or order re-issue:

1. **7.0s Single-Pass Melee Pull-Out (`Shift ATTACK → EXIT MOVE`, no auto-looping)**:
   - Measures true physical weapon-reach contact via `Group + 0xCF0` (`+0xD04` count, `+0xD08` entries, rebuilt every `100ms` by `0x1430B4688`) against the exact `AttackOrder->target_root` (`order + 0x40`) on the 10 Hz battle clock (`0x03D0F288`), strictly isolated per `(UnitRoot, order_serial, target_root)`.
   - Manual RMB replaces `order_serial` and cancels immediately.
   - At `7000ms` (configurable via `bsc_v4_set_attack_exit_ms`), runs CA's native 3-step teardown (`arena_clear 0x02FA718C → group_stop_reset 0x030B004C → group_member_stop 0x030B5DF4`), marks `AttackOrder` complete (`slot + 0x38 = 1`), lets `order_queue_ticker` natively pop to the queued `MoveOrder`, and sets **`queue_ctx + 0x2D1C = 0x0101`** (`UnitRoot + 0x2F94/+0x2F95`) to fire CA's native `FUN_143021c9c → event 0x1F58 (NewPlayerOrder)`, cleanly exiting the autonomous melee FSM (`UnitRoot + 0x3C78`) so the queued `MoveOrder` is not wiped 2 ticks later.
2. **Seamless `Shift MOVE → ATTACK` Momentum Handoff**:
   - In vanilla WH3, `AttackOrder->vt[0x38]` returns `0` (`0x1408CF5C0`), preventing `0x143023E34` from chaining `MoveOrder → AttackOrder` and causing a 2–4s brake-and-reform stall before charging.
   - Hook 6 detects a queued `AttackOrder` immediately following an active `MoveOrder` and hands off seamlessly at `commit_r = clamp(speed * 1.35s, 7m, 13m)` (capped at `40%` of initial distance, `active_ticks >= 3`, `dy < 5m` wall-elevation guard) without stopping soldiers.

---

## 4. How `v2.0.0` Bridges the Gap (6-Hook Architecture & Packaging)

| Hook | RVA (`1cc5f0d2`) | Role | Exact Intervention |
|---|---:|---|---|
| **Hook 1** | `0x030BCB18` | `corridor_slot_engine` | Cuts rank backtracking across `>70°` bends (`dot < 0.35`); emits unclamped parallel ranks with siege-wall rollback (`>25%` invalid slots). |
| **Hook 2** | `0x0328F664` | `group_dispatch` | Unified `12.0m` corner-commit state machine + invokes CA's own `slot_reassign(0x1430B556C, param_2=1)` once per sharp bend (zero corner stall). |
| **Hook 3** | `0x032745F4` | `task_pre2` | Active non-detached front-rank `p25` progress + `12.0m` parallel hairpin-jump guard. |
| **Hook 4** | `0x03272988` | `seg_lookup` | Suppresses Stage-1 exit-edge pullback on `>70°` bends / backward slots while keeping gentle turns & special navmesh vanilla. |
| **Hook 5** | `0x02F4B56C` | `route_eval` | Holds lookahead at `(last_pre_q, 1.0)` while `>12m` from corner; skips `>70°` zero-radius wedges with `0.35x` carry-forward. |
| **Hook 6** | `0x03022EA8` | `order_queue_ticker` | 7.0s `Shift ATTACK → EXIT MOVE` (native teardown + `0x2D1C = 0x0101` melee-FSM exit) + seamless `Shift MOVE → ATTACK` handoff. |

- **Global Safety Guards**: Airborne units (`UnitRoot + 0x154 != 0`), special navmesh (`RouteSegment +0x88/+0x94 != 0`: walls/gates/ramps/ladders), single entities (`count < 4`), ordinary RMB, and `0°–45°` gentle curves remain 100% vanilla.
- **Self-Contained Steam `.pack`**: `zzz_better_shift_command_steam.pack` bundles a stripped static x64 DLL (`bsc_native_shift.dll`, imports ONLY `KERNEL32.dll` + Windows UCRT, zero MinHook) exporting `luaopen_bsc_native_shift` (WH3 float32 Lua 5.1 ABI, pinned via `GET_MODULE_HANDLE_EX_FLAG_PIN`) and a ~121-line pure Lua bootstrapper (`script\battle\mod\better_shift_command.lua`, zero legacy Lua order re-issue).
- **Multi-Version Maintenance**: All 26 RVAs live in `kBuildProfiles[]` (runtime `(TimeDateStamp, SizeOfImage)` + 6-prologue byte check; unsupported WH3 versions safely no-op with `rc = -1`). For future WH3 updates, run offline `python -B src/native_shift/tools/port_new_wh3_build.py <Warhammer3.exe>` (~1 second, resolves 26/26 RVAs + verifies 10/10 struct offsets) and append the generated profile to `kBuildProfiles[]`.

---

## 5. Verification & Closure Record

- **Offline Automated Verification**:
  - `test_offline.exe`: `257/257` PASS (PE fingerprint, `BuildProfile` lookup, 6-prologue byte-exact match against `Warhammer3.exe`, all 11 Hook 6 scenarios, `35.4M+` concurrent 4-thread install/uninstall calls).
  - `verify_dll_exports.py`: 10/10 exports PASS (`216 B` stats, PE guard refusal on non-WH3 host).
  - `build_native_pack.py`: Deterministic PFH5 Mod `.pack` round-trip verification PASS.
  - `port_new_wh3_build.py`: `26/26` RVAs bit-for-bit match & `10/10` struct offsets verified on `1cc5f0d2`.
  - GitHub Actions Windows CI (`.github/workflows/native-shift-v2-ci.yml`): PASS on `windows-latest`.
- **Live Verification**:
  - Direct injection (`PID 30000` / `PID 31228`): confirmed sharp-turn fluidity, zero corner stall, `2/2` exact 70-tick (`7.0s`) melee pull-outs, and seamless `Shift MOVE → ATTACK`.
  - Self-contained `.pack` drop-in (`Total War WARHAMMER III\data\zzz_better_shift_command_steam.pack`, zero external injector): auto-materialized `bsc_native_shift.dll` and ran cleanly across **2 consecutive battles** (`bsc_native_shift_boot.log`: `ACTIVE version=2.0.0-native-1cc5f0d2 rc=0 (6 native hooks enabled)` x2).
