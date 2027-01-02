# Better Shift Command (BSC) — Native Development Version Changelog

Canonical version ledger for all native milestones built on top of the R1–R100 reverse-engineering baseline (`5180272`). Every release/milestone branch and tag MUST add an entry here recording:
- Target `Warhammer3.exe` fingerprint (`SHA256` / `TimeDateStamp` / `SizeOfImage`)
- What changed, why it changed, and what failure mode it fixed
- Exact offline & live verification evidence + honest status flags

> **Branch Policy**: Non-`main` branches (`milestone/*`, `feat/*`, `research/*`) and milestone tags may be committed and pushed as work progresses. **`main` and Steam Workshop releases require explicit user confirmation.**

---

## `v2.0.0` / `bsc-native-v4.2.3-1cc5f0d2` (Self-Contained `.pack` + `BuildProfile`) — 2026-12-28
- **Branch / Tag**: `feat/shift-attack-exit-7s` → `main` (`v2.0.0`, milestone tag `bsc-native-v4.2.3-1cc5f0d2`)
- **Target EXE**: `Warhammer3.exe` (`wh3-1cc5f0d2-ts6B12164D`: `SHA256 = 1cc5f0d2...`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Primary Reports**: [N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md](N1_FINAL_ROOT_CAUSE_AND_V2_ARCHITECTURE_SUMMARY.md) · [N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md](N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md)
- **Canonical Production Source (`main`)**: [src/native_shift/](../../src/native_shift/README.md) (feature branch history on `feat/shift-attack-exit-7s`)
- **Summary of Changes**:
  - Inherits all 5 frozen v4.1 sharp-turn hooks verbatim and adds **Hook 6 (`order_queue_ticker` @ `RVA 0x03022EA8`, 15B)** covering:
    1. **P2 Native `Shift ATTACK → EXIT MOVE` (7.0s single-pass pull-out, NO auto-looping)**: zero-lag `Group + 0xCF0` per-target physical weapon-reach contact (10 Hz clock `0x03D0F288`), `(UnitRoot, order_serial, target_root)` isolation, native 3-step SC5 teardown (`arena_clear → group_stop_reset → group_member_stop`), plus **`queue_ctx + 0x2D1C = 0x0101`** native `NewPlayerOrder (0x1F58)` handoff exiting `UnitRoot + 0x3C78` melee FSM (preventing 2-tick queue wipe).
    2. **Seamless `Shift MOVE → ATTACK` Momentum Handoff** (flag bit 6 `0x40`, `l6_move_to_attack_handoffs`): eliminates vanilla 2–4s brake-and-reform stall caused by `AttackOrder->vt[0x38] == 0` by handing off at `clamp(speed * 1.35s, 7m, 13m)` (40% proportional cap + 5m elevation guard) without stopping soldiers.
    3. **Self-Contained Steam `.pack` Packaging**: WH3 float32 Lua 5.1 C-module export `luaopen_bsc_native_shift` (DLL pinned via `GET_MODULE_HANDLE_EX_FLAG_PIN`, per-battle cache flush on re-entry), pure ~121-line Lua loader (zero legacy Lua reissue), and deterministic PFH5 pack builder (`zzz_better_shift_command_steam.pack`, `916 KB`, zero MinHook dependency).
    4. **Multi-Version `BuildProfile` Table & Cross-Build Auto-Porter**: Refactored all 26 RVAs into `kBuildProfiles[]` with runtime `(TimeDateStamp, SizeOfImage)` lookup (`bsc_v4_get_active_profile()` + Lua `profile()`, 10 exports total) and added `tools/port_new_wh3_build.py` (resolves all **26/26 RVAs** + verifies **10/10 struct offsets** in ~1s via `.text` masked AOBs + call-graph decoding, independent of Denuvo section names).
- **Verification**:
  - Offline: `257/257` checks PASS (`BuildProfile` lookup + all 6 prologues byte-exact against `Warhammer3.exe`, all 11 Hook 6 scenarios, `33.7M+` concurrent MT calls) + 10-export ABI smoke PASS (`216 B` stats, `KERNEL32.dll` + Windows UCRT only) + PFH5 `.pack` round-trip verification PASS + `port_new_wh3_build.py` `26/26` RVAs & `10/10` struct offsets PASS.
  - Live: Direct injection on `PID 31228` confirmed (**"非常好"**) for 7.0s pull-out (`2/2` exact `70`-tick exits) & seamless `Move → Attack`; self-contained `zzz_better_shift_command_steam.pack` dropped directly into `data/` auto-materialized and activated across **2 consecutive battles** (`bsc_native_shift_boot.log`: `ACTIVE version=2.0.0-native-1cc5f0d2 rc=0` x2; user confirmed **"自动加载了，效果挺好的。"**).
- **Status**: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = true` | `GAMEPLAY_FIX_PROVEN = false` *(live `.pack` verified by user; formal paired vanilla-vs-patched PSS archive pending)*.

---

## `bsc-native-v4.1-1cc5f0d2` — 2026-12-27 (Frozen Milestone)
- **Branch**: `milestone/native-shift-v4.1-1cc5f0d2`
- **Target EXE**: `Warhammer3.exe` (`SHA256 = 1cc5f0d2...`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Primary Report**: [N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md](N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md)
- **Source**: Frozen on branch `milestone/native-shift-v4.1-1cc5f0d2` / tag `bsc-native-v4.1-1cc5f0d2` (superseded in `main` by [src/native_shift/](../../src/native_shift/README.md))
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
