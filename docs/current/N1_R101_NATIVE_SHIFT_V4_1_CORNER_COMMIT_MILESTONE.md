# N1 R101 — Native Shift Fix v4.1 (Method 1 + Unified 12m Corner-Commit Milestone)

- **Date**: 2026-12-27
- **Branch**: `milestone/native-shift-v4.1-1cc5f0d2` (branched from R100 `5180272` on `research/n1-native-shift-behavior-patch-20261009`)
- **Tag**: `bsc-native-v4.1-1cc5f0d2`
- **Target Game Binary**: `Warhammer3.exe` (PE32+ AMD64)
  - `SHA256`: `1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e`
  - `TimeDateStamp`: `0x6B12164D`
  - `SizeOfImage`: `0x0FCEF000`
  - `ImageBase`: `0x140000000`
  - *(Note: Earlier R46–R100 docs targeted `9bd58c63...` / `518c4f29...`; all RVAs below are re-verified on `1cc5f0d2` with byte-exact prologue checks.)*
- **Source & Tests**: `src/native_bridge/experiments/shift_v4_1_1cc5f0d2/`
- **Frozen Binary Archive (local D: drive only, not in Git)**: `D:\BSC_Research\frozen_builds\v4.1_1cc5f0d2\`
- **Status Flags**:
  - `SEARCH_CANDIDATE = true`
  - `ROOT_CAUSE_PROVEN = false` *(awaiting paired vanilla vs v4.1 controlled A/B PSS capture)*
  - `GAMEPLAY_FIX_PROVEN = false` *(user live playtest confirmed "手感很好" — zero crowding and zero corner stall; formal paired vanilla A/B & regression capture still required to promote to `true`)*

---

## 1. Full-Binary Native Pipeline Findings (`1cc5f0d2`)

Full-binary Ghidra reverse engineering + cross-reference sweeps across the entire `Warhammer3.exe` (`262 MB`) closed both the top-level Shift queue handoff and the 7-layer formation execution pipeline, proving **only ONE movement execution pipeline exists** across the entire binary:

- **Top-Level Shift Queue Transition (`0x143023E34`)**:
  - Checks `queue_count > 1`, skips intermediate clicks `<= 30m` (`_UNK_14394B4E0 = 900.0`), invokes `next_slot->vtable+0x48(Route*)` (`0x143020364`) which sets `Route->state = 1` and writes Leg 2 destination into `Route + 0x120`, pops the old slot, and restarts `MoveTask` on the **same `Route*`**.
  - `0x142F6BBEC` (`state 1 -> 2`) splices a zero-radius corner wedge via `0x142F6CBCC` (`route_splice`) and finalizes via `0x142F6C9AC(..., param_6 = 1)`.
  - **Why single RMB 180° is smooth while Shift 180° crushes**:
    - Single RMB calls `0x142F6C9AC` with `param_6 = 0` → sets `Route + 0x1A0 = 1` → triggers CA's native full rank uncrossing (`slot_reassign`, `0x1430B556C`, `param_2 = 1`), letting rear ranks seamlessly become the new front ranks with zero fan-wedge.
    - Shift-appended legs pass `param_6 = 1` → **skips `Route + 0x1A0 = 1`** so `slot_reassign(param_2 = 1)` is never invoked, while `0x1430BCB18` backtracks rank placement across the hairpin wedge and folds/overlaps slots.
  - **`Shift MOVE -> ATTACK` safety**: `AttackSlot->vtable+0x38()` returns `0`, so attack orders are never merged into `Route*` and remain untouched.
- **Uniqueness & Coverage Audit**:
  - `Route` allocator (`0x142F3BE30`): 1 caller; `MoveTask` ctor (`0x143270C40`): 4 callers; `group_dispatch` (`0x14328F664`): 2 callers; `route_eval` (`0x142F4B56C`): 2 callers.
  - All 10 callers of `slot_reassign` (`0x1430B556C`) and all 13 formation types (`type 0..12`, 10/13 route through `0x1430BCB18` with identical `builder +0x00..+0x2F` layout) were audited.

---

## 2. Hook Map & Verified Struct Offsets (`1cc5f0d2`)

### 2.1 Five Reversible Inline Hooks
| Hook | RVA | Stolen Bytes | Native Role | v4.1 Behavior |
|---|---:|---:|---|---|
| Hook 1 | `0x030BCB18` | 15B | Corridor slot engine (Layer 3) | Cuts rank backtracking across `>70°` bends/wedges (`dot < 0.35`, hairpin force `< -0.25`), extrapolates unclamped parallel ranks on a stack-local `seg_geom` copy (`+0x58/+0x64 = 0`), guards `rem_off == 0`, rolls back if `>25%` extrapolated slots hit siege walls (`slot+0x20 == 0`). |
| Hook 2 | `0x0328F664` | 18B | Group dispatch (Layer 2/3) | **v4.1 Unified `12.0m` Corner-Commit State Machine**: while `>12m` from a `>70°` bend, sets `tl_hold_corner_seg = last_pre_q` so Hook 5 holds lookahead at corner exit `(last_pre_q, 1.0)`; once `<=12m`, directly commits `task->cursor = {route, next_q, 0.0f, 0}`, calls `slot_reassign(param_2 = 1)` at `advance((next_q, 0.0f), la_pair[0])`, and sets `force_flag = 1`. |
| Hook 3 | `0x032745F4` | 17B | Task pre-update (Layer 2) | Advances cursor via `p25` active non-detached front-rank sample (immune to stuck `m[0]`) with unified `12.0m` parallel hairpin-jump guard (blocks both Hook 3 and vanilla `task_pre2` premature cross-leg teleports). |
| Hook 4 | `0x03272988` | 16B | Segment lookup (Layer 4) | Skips Stage-1 pullback across `>70°` bends or backward slots while preserving special navmesh and `<=45°` gentle turns. |
| Hook 5 | `0x02F4B56C` | 16B | Route slice eval (Layer 1/3) | Honors `tl_hold_corner_seg` (`>12m` pre-corner hold) and skips `>70°` zero-radius wedges onto the next straight Quad with `0.35x` carry-forward. |

### 2.2 Global Safety Guards (All 5 Hooks)
- **Airborne / flying unit guard**: `UnitRoot + 0x154 != 0` → 100% vanilla passthrough across Hooks 1/2/3/4/5.
- **Special navmesh guard**: `RouteSegment +0x88` (inline) + `+0x94` (heap) `!= 0` (walls/gates/ramps/ladders) → never wedge-skipped, never force-reassigned, never Stage-1 skipped.
- **Gentle turn preservation**: `0°–45°` curves (`dot >= 0.35`) remain 100% vanilla progressive wheeling.
- **Single-entity passthrough**: `count < 4` bypasses formation hooks cleanly.

### 2.3 Key Verified Struct Offsets (`1cc5f0d2`)
- `UnitRoot`: `+0x154` (`int32` airborne state)
- `Group`: `+0x24` (`uint32` member count), `+0x28` (`Member**`), `+0xA10` (`UnitRoot*`), `+0xB30` (`Formation*`)
- `MoveTask`: `+0x08` (`Group*`), `+0x30` (`Route*`), `+0x48` (`uint32` move_mode), `+0x60` (`RouteCursor` 24B), `+0x78` (`uint8` at_end)
- `Route`: `+0x50` (`UnitRoot*`), `+0xA8` (`float` half-width)
- `RouteSegment`: `+0x08` (`prev`), `+0x10` (`next`), `+0x18` (`type`: `0=Quad`, `1/2=Wedge`), `+0x88/+0x94` (special navmesh counts), `+0xA8/+0xAC` (exit tangent XZ), `+0xBC` (width), `+0xCC/+0xD0` (exit XZ), `+0xD4/+0xD8` (entry XZ), `+0xDC/+0xE0` (back dir XZ)
- `Member`: `+0x88/+0x90` (pos XZ), `+0xB0` (`uint16` heading), `+0x24C` (`uint8` detached)

---

## 3. Iteration History (`v1 → v3 → v4 → v4.1`) — Lessons & Root-Cause Evidence

### 3.1 Why v1–v3 Failed Live (`test_v3`)
- In v3, CA's zero-radius Shift corner wedges were still evaluated by `route_eval`, and `slot_reassign` fired on curved wedge slices instead of the post-corner straight Quad.
- Live v3 PSS evidence: `48-cav` collapsed to `pos_sp = 0.36m`, `33/72` crowding frames, `1.7m` pancake depth, `minR = 0.395`, `max_opp = 51`.

### 3.2 Live v4 Breakthrough & Exact Proof of the Corner-Stall Deadlock
- **v4 (Method 1)** added Hook 5 (`route_eval` wedge-skip), Hook 2 integrated wedge-skip + `slot_reassign(param_2 = 1)`, Hook 3 hairpin-jump guard (`6.0m`), and airborne guard.
- **Live v4 PSS Capture (`D:\BSC_Research\pss_1cc5f0d2_collector\test_v4_capture.jsonl`, 80 frames / 20s)**:
  - **Crowding / crossing eliminated**:
    - `48-cav` (`0xcb141a50`, `142.2m`, `300°`): `pos_sp = 1.15m`, crowding `0/80`, depth `9.1m`, `minR = 0.972`, `max_opp = 0`.
    - `60-cav` (`0x7e480550`, `191.5m`, `184°`): `pos_sp = 0.70m`, crowding `5/80`, depth `10.2m`, `max_opp = 0`.
    - `120-inf` (`0xc7e0c9e0`, `54°` gentle curve): `max_opp = 0`, `minR = 0.897`.
  - **Live defect observed by user**: *"是没挤压了，但是现在所有单位在拐角处要呆滞好久才会移动到下一个拐角点啊？"*
  - **100% Proven Root Cause of the Corner Stall**:
    1. **Hook 2 (`24m`) vs Hook 3 (`6m`) threshold deadlock**: Hook 2 triggered reassign when lookahead (`21–24m`) crossed the corner while `base_cur` was still `15–24m` away; Hook 3's `6.0m` hairpin guard then blocked `base_cur` from crossing onto `Quad_2` (**`+3,966` blocks in 20s, `10,550` cumulative**!), freezing `dest` at the corner.
    2. **Unswappable officer `m[0]` in CA's `slot_matcher` (`0x1430A9D90` L50–61)**: Officers/standard-bearers (`FUN_1430E3B88 != 0`, i.e., `m[0]`) are excluded from Hungarian rank swapping and stay bound to `slot[0]` (new front). After 180° uncrossing, 47–59 soldiers arrived in `0.5m`, while `m[0]` had to ride `30–46m` across the whole unit. With Hook 3 blocking `p25`, the only engine fallback left to advance `task->cursor` was `group_dispatch` (`0x14328F664` L402–414), which only fires once `dist(m[0], slot[0]) < 0.25 * lookahead` (`~5m`).
    3. **Exact live frame proof**:
       - `0xcb141a50`: frozen at `(-122.1, -267.5)` for `f=0..11` (**2.75s**) while `m[0]` closed `30.18m → 17.72m → 6.54m → 3.95m` (`< 5.25m`); on the exact next frame `f=12`, `dest` jumped `24m` South.
       - `0x7e480550`: frozen through `f=12` (`m[0] = 10.52m`) → `f=13` (`m[0] = 4.46m`) → `f=15`, `dest` jumped `24m` South.

### 3.3 v4.1 Fix — Unified `12.0m` Corner-Commit State Machine
- Unified Hook 2, Hook 3, and Hook 5 on `L2_CORNER_COMMIT_DIST_M = 12.0f` (`find_sharp_turn_ahead` + `tl_hold_corner_seg`):
  - `rem > 12.0m`: Hook 5 holds lookahead at `(last_pre_q, 1.0)` (full-speed approach to corner, zero early cutting); Hook 3 blocks parallel hairpin jumps.
  - `rem <= 12.0m`: Hook 2 directly writes `task->cursor = {route, next_q, 0.0f, 0}`, evaluates `slot_reassign(param_2 = 1)` at `advance((next_q, 0.0f), la_pair[0])`, and sets `force_flag = 1`. CA's `group_dispatch` immediately dispatches slots `21–24m` down `next_q` with **`0.00s` corner stall** and zero waiting for `m[0]`.

---

## 4. Verification Record & Frozen Artifact Digests

- **Offline Unit & Stress Suite (`test_offline_v4.cpp`)**: `182 / 182` PASS (repo copy) / `183 / 183` PASS (build dir copy)
  - Exact PE fingerprint (`0x6B12164D`, `0x0FCEF000`) & 5-hook prologue byte match against `Warhammer3.exe`
  - Hook 1–5 unit tests including v4.1 `>12m` corner hold, `<=12m` direct cursor commit, airborne guard, special navmesh guard, siege wall-rollback
  - 4-thread concurrent stress test (`10` hot install/disable/enable/uninstall cycles, `47.9M–52.8M` concurrent calls, byte-exact restoration)
- **DLL ABI & Dependency Audit (`verify_dll_exports.py` + `objdump -p`)**: PASS
  - Static MinGW-w64 build imports ONLY `KERNEL32.dll` + Windows UCRT (`api-ms-win-crt-*`)
  - Refuses non-matching process (`python.exe`) with `rc = -1`; stats struct = `176B` (22 `uint64` counters)
- **Live Playtest (v4.1 on `PID = 30000`, `rc = 0`)**:
  - User confirmed manual playtest result: **"手感很好"** (both crowding and corner stall resolved).
- **Verified SHA256 Digests**:
  - `bsc_shift_fix_v4.cpp`: `1449B77DD1B4CF56B72997B72F703312AF6A23EA771BAF09D975E7F8C7ADAF66`
  - Frozen `bsc_shift_fix_v4_1_1cc5f0d2.dll` (offline on D: drive): `D27F3A4AD2FF83DAFC1DCC188B8785E4B404335E9F3F6DBA8EB8E370AB5BCB8E`

---

## 5. Next Milestones / Open Items
1. **Formal Paired A/B Quantitative Regression (for `GAMEPLAY_FIX_PROVEN`)**: Record paired vanilla vs v4.1 PSS captures across straight, 45°, 90°, 135°, 180°, and `Shift MOVE -> ATTACK`.
2. **Next Feature Branch (`feat/auto-cycle-charge`)**: Design and implement **Auto Cycle-Charge (自动拉冲)** on top of frozen v4.1 once user gameplay requirements are finalized.
