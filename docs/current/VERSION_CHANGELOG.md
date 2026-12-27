# Better Shift Command (BSC) — Native Development Version Changelog

Canonical version ledger for all native milestones built on top of the R1–R100 reverse-engineering baseline (`5180272`). Every release/milestone branch and tag MUST add an entry here recording:
- Target `Warhammer3.exe` fingerprint (`SHA256` / `TimeDateStamp` / `SizeOfImage`)
- What changed, why it changed, and what failure mode it fixed
- Exact offline & live verification evidence + honest status flags

> **Branch Policy**: Non-`main` branches (`milestone/*`, `feat/*`, `research/*`) and milestone tags may be committed and pushed as work progresses. **`main` and Steam Workshop releases require explicit user confirmation.**

---

## `bsc-native-v4.2-1cc5f0d2` (Prototype) — 2026-12-27 (Feature Branch, Pre-Live-Test)
- **Branch**: `feat/shift-attack-exit-7s` (branched from `milestone/native-shift-v4.1-1cc5f0d2` / `0ec6e03`)
- **Target EXE**: `Warhammer3.exe` (`SHA256 = 1cc5f0d2...`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Primary Report**: [N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md](N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md)
- **Source**: [src/native_bridge/experiments/shift_v4_2_attack_exit_1cc5f0d2/](../../src/native_bridge/experiments/shift_v4_2_attack_exit_1cc5f0d2/README.md)
- **Summary of Changes**:
  - Inherits all 5 frozen v4.1 sharp-turn hooks verbatim and adds **Hook 6 (`order_queue_ticker` @ `RVA 0x03022EA8`, 15B)** implementing **P2: Native `Shift ATTACK → EXIT MOVE` (7.0s pull-out, single pass, NO auto-looping)**.
  - Eliminates all 4 historical Lua/CorePath BSC pitfalls natively:
    1. **Zero `melee=true` 1.5s–5s lag**: reads real-time per-target physical weapon-reach contact directly from `Group + 0xCF0` (`+0xD04` count / `+0xD08` 16B entries), rebuilt from scratch every `100 ms` battle tick (`RVA 0x03D0F288`) by `0x1430B4688`.
    2. **Chase-safe & target-specific**: only accumulates Battle Model Time when `entry.target_unit == AttackOrder->target_root` (`order+0x40`) and `engaged_members >= min_engaged` (`1/2/3` adaptive by squad size), and `top_task VTable == MeleeAttackShortTask (0x03AC6000)` with `bldg_target == nullptr`.
    3. **Instant manual RMB cancel & zero 2nd-charge stale credit**: tracker strictly keyed by `(UnitRoot, monotonic order_serial, target_root)` and wiped on any manual override or order pop.
    4. **Zero SC5 sticky-melee gap**: at `7000 ms` (configurable via `bsc_v4_set_attack_exit_ms(500..30000)` + flag bit 5 `0x20`) with a queued `MoveOrder (0x03912238)` next, synchronously calls CA's native 3-step teardown (`arena_clear 0x02FA718C` → `group_stop_reset 0x030B004C` → `group_member_stop 0x030B5DF4`) before marking `AttackOrder` complete so CA natively pops to `MoveOrder`.
- **Verification**:
  - Offline: `239/239` checks PASS (all 6 prologues byte-exact against `Warhammer3.exe`, all 10 Hook 6 anti-pitfall scenarios, `28.1M+` concurrent 4-thread stress calls) + DLL ABI smoke PASS (8 exports, `208 B` stats, `KERNEL32.dll` + Windows UCRT only).
  - Live: **PENDING** user-approved battle test.
- **Status**: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = true` *(historical P2/SC5 failure modes)* | `GAMEPLAY_FIX_PROVEN = false`.

---

## `bsc-native-v4.1-1cc5f0d2` — 2026-12-27 (Frozen Milestone)
- **Branch**: `milestone/native-shift-v4.1-1cc5f0d2`
- **Target EXE**: `Warhammer3.exe` (`SHA256 = 1cc5f0d2...`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Primary Report**: [N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md](N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md)
- **Source**: [src/native_bridge/experiments/shift_v4_1_1cc5f0d2/](../../src/native_bridge/experiments/shift_v4_1_1cc5f0d2/README.md)
- **Summary of Changes**:
  - **Method 1 (5 Reversible Native Hooks)** on `0x030BCB18`, `0x0328F664`, `0x032745F4`, `0x03272988`, `0x02F4B56C`: skips `>70°` zero-radius Shift wedges, extrapolates unclamped parallel ranks with siege wall-rollback, triggers native `slot_reassign(param_2 = 1)` on sharp bends, guards airborne units (`UnitRoot + 0x154 != 0`) and special navmesh (`+0x88/+0x94 != 0`), and preserves `0°–45°` wheeling / ordinary RMB / `Shift MOVE -> ATTACK`.
  - **v4.1 Unified `12.0m` Corner-Commit State Machine**: Fixed the v4 `2.0–2.75s` corner stall caused by Hook 2 (`24m`) vs Hook 3 (`6m`) threshold deadlock + CA's unswappable officer `m[0]` in `slot_matcher` (`0x1430A9D90`). At `rem > 12m`, Hook 5 holds lookahead at `(last_pre_q, 1.0)`; at `rem <= 12m`, Hook 2 directly commits `task->cursor = (next_q, 0.0f)` and triggers full uncrossing `la_pair[0]` down `next_q` (`0.00s` stall in offline sim).
- **Verification**:
  - Offline: `182/182` repo checks PASS (`47.9M` concurrent 4-thread stress calls, 5-prologue byte-exact EXE verification) + DLL ABI smoke PASS (`KERNEL32.dll` + Windows UCRT only).
  - Live: v4 PSS capture proved zero crowding (`48-cav` `0/80`, `max_opp = 0`, `9.1m` depth); v4.1 live playtest on `PID 30000` (`rc = 0`) confirmed by user as **"手感很好"** (zero crowding, zero corner stall).
- **Status**: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = false` | `GAMEPLAY_FIX_PROVEN = false` (pending paired vanilla vs v4.1 A/B capture).

---

## `R100` (`5180272`) — 2026-11-29 (Pre-v4 Research Baseline)
- **Branch**: `research/n1-native-shift-behavior-patch-20261009`
- **Target EXE**: `Warhammer3.exe` (`SHA256 = 9bd58c63...`, `TimeDateStamp = 0x6ACEC6F4`)
- **Summary**: Completed R1–R100 static pipeline mapping and isolated Windows PSS VA-clone diagnostic prototype (`SEARCH_CANDIDATE = false`, no gameplay patch yet).
