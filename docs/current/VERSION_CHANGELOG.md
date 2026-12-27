# Better Shift Command (BSC) — Native Development Version Changelog

Canonical version ledger for all native milestones built on top of the R1–R100 reverse-engineering baseline (`5180272`). Every release/milestone branch and tag MUST add an entry here recording:
- Target `Warhammer3.exe` fingerprint (`SHA256` / `TimeDateStamp` / `SizeOfImage`)
- What changed, why it changed, and what failure mode it fixed
- Exact offline & live verification evidence + honest status flags

> **Branch Policy**: Non-`main` branches (`milestone/*`, `feat/*`, `research/*`) and milestone tags may be committed and pushed as work progresses. **`main` and Steam Workshop releases require explicit user confirmation.**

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
