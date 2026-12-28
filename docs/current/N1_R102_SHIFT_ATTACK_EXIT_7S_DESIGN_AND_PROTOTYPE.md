# N1 R102 — Native `Shift ATTACK → EXIT MOVE (7.0s)` Reverse Engineering & BSC v4.2 Prototype

- **Date**: 2026-12-27
- **Branch**: `feat/shift-attack-exit-7s` (branched from frozen milestone `milestone/native-shift-v4.1-1cc5f0d2` / `0ec6e03`)
- **Target Binary**: `Warhammer3.exe` (`SHA256 = 1cc5f0d28af854586e1c66322954bab63b3ce08c3c3cf4121772cbe5a23c4b1e`, `ImageBase = 0x140000000`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`)
- **Primary Source**: [src/native_bridge/experiments/shift_v4_2_attack_exit_1cc5f0d2/](../../src/native_bridge/experiments/shift_v4_2_attack_exit_1cc5f0d2/README.md)
- **Status Flags**:
  - `SEARCH_CANDIDATE = true` (v4.2 6-hook prototype compiled and offline-verified)
  - `ROOT_CAUSE_PROVEN = true` *(specifically for the 4 historical BSC ATTACK → EXIT / SC5 sticky-melee failure modes, statically proven via Ghidra 12.2 on `1cc5f0d2`)*
  - `GAMEPLAY_FIX_PROVEN = false` *(pending user-approved live battle verification of v4.2)*

---

## 1. Product Requirement & Historical Pitfall Audit

Per [PRODUCT_CONTRACT.md](PRODUCT_CONTRACT.md) (§P2), [DEVELOPMENT_HISTORY.md](../past_doc/DEVELOPMENT_HISTORY.md), [MCT_POLICY_SCHEMA_D1.md](../past_doc/design/MCT_POLICY_SCHEMA_D1.md), and `validation_corepath_rc8/second_charge_legacy_research.txt`, **P2 (`Shift ATTACK → EXIT MOVE`)** is strictly:

1. **Player-queued Shift path trigger (single pass, NO auto-looping)**: The player queues `Shift: ATTACK enemy -> MOVE pull-back point` (optionally followed by additional Shift waypoints). This is **NOT** an AI cycle-charge bot.
2. **7.0s verified melee engagement timer**: Accumulate `7000 ms` of Battle Model Time **only while genuinely engaged in melee with the exact `AttackOrder` target**. Chase/approach time before contact does NOT count; game pause freezes the clock; `0.5x / 2x / 3x` battle speed scales accurately; if the enemy shatters/dies before `7.0s`, CA's native queue advances to `MOVE` untouched.
3. **Instant manual cancellation**: Issuing any normal non-Shift RMB command immediately cancels the pull-out plan.

### Why Legacy Lua BSC (v1.x / CorePath RC8) Hit 4 Severe Pitfalls

Reviewing the repository's historical audit (`ATTACK_OUTCOME_DATAFLOW.txt`, `OPEN_ISSUES.md`, `DECISION_LOG.md`, `second_charge_legacy_research.txt`) identified four structural traps that plagued all previous Lua-based implementations:

| # | Historical BSC Pitfall | Root Mechanism in Vanilla Engine |
|---|---|---|
| **P1** | **`melee=true` 1.5s–5.0s Lag & Hysteresis** | Lua's `is_in_melee()` reads `UnitRoot + 0x3D22 / 0x3D2C / 0x3D30`, which carries CA's artificial 1.5s–5.0s post-contact cooldown hysteresis. A unit that already pulled out still reports `is_in_melee() == true`, corrupting timers and triggering false engagement. |
| **P2** | **Wrong-Target / Grazing-Straggler / 2nd-Charge Stale Credit (`A1 → P1 → A2`)** | Lua lacks native `AttackOrder` target pointers and monotonic `order_serial`. When a cavalry unit rides past enemy B on the way to A, or charges `A1 → P1 → A2`, stale `melee=true` from `A1` immediately expires `A2` on frame 1 or counts grazing single-model contact during pursuit. |
| **P3** | **SC5 Sticky-Melee Gap (`ACCEPTED ≠ Disengaged`)** | Even when `AttackOrder` is popped or `move_to_position()` is accepted by the UI/queue layer, individual soldiers remain locked in `Member + 0x490` (`MeleeEngageOrder`) because `Group + 0x8F0` (`GroupMeleeAttackOrder`) and `Group + 0x848` (`MeleeSubtask`) keep re-issuing `member->vtable+0x358` during the 1–5 tick A* pathfinding delay of `MoveShortTask`. Soldiers ignore the pull-out and dive back into melee. |
| **P4** | **Shadow-Queue Dual-Writer Rollback (`MOVE → ATTACK` stall)** | Legacy Lua ran a shadow command queue and re-issued `move()` / `attack()` through `script_unit`, racing CA's native 40-slot ring queue and causing order rollbacks or dropped `ATTACK` commands. |

---

## 2. Static Reverse Engineering Findings (`Warhammer3.exe` `1cc5f0d2`)

Using headless Ghidra 12.2 (`D:\BSC_Research\ghidra_project\WH3_1cc5f0d2.gpr`, outputs `01..22*.txt`), the complete native `OrderQueue → AttackOrder → MeleeAttackShortTask → Group+0xCF0 → Member+0x490` pipeline was decompiled and verified:

### 2.1 Order Queue Ticker & Exact 40-Slot Ring Layout

- **`order_queue_ticker`**: **RVA `0x03022EA8`** (`VA 0x143022EA8`), called once per Battle Simulation Tick on `queue_ctx = UnitRoot + 0x278`.
  - Exact 15-byte RIP-free prologue:
    `48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20` (`MOV [RSP+8],RBX; MOV [RSP+10],RSI; PUSH RDI; SUB RSP,0x20`).
  - `queue_ctx + 0x00` = `UnitRoot*`
  - `queue_ctx + 0x08` = `arena*` (`UnitRoot + 0x2FA0`)
  - `queue_ctx + 0x10` = `slot_ring[40]` (stride `0x120`)
  - `queue_ctx + 0x2D10` = `uint32_t queue_count` (`UnitRoot + 0x2F88`)
  - `queue_ctx + 0x2D14` = `uint32_t queue_head` (`UnitRoot + 0x2F8C`)
- **Slot Layout** (`head_slot_ticker` @ `0x143022F1C`, `destroy_slot` @ `0x142F915F8`, `pop_queue` @ `0x142FA7140`):
  - `slot + 0x18` = embedded `order_this` (polymorphic order object)
  - `slot + 0x38` (`order + 0x20`) = `uint8_t is_complete`
  - `slot + 0x3C` (`order + 0x24`) = `uint32_t active_ticks`
  - `slot + 0x118` = `uint8_t valid`, `+0x119` = `started`, `+0x11A` = `clear_arena_on_start`, `+0x11B` = `destroy_on_complete`
  - When `slot + 0x38 != 0`, `0x143022F1C` skips `order->update()` (`0x143023D50`), invokes `AttackOrder::~dtor` (`0x142FEC068`, trivial vtable reset with zero heap side effects), and `0x143022EA8` pops the head slot via `0x142FA7140`, cleanly advancing to the next queued Shift order (`MoveOrder`) while leaving slots `head+2, head+3...` completely intact.

### 2.2 Verified Order & ShortTask VTables and Fields

| Symbol | RVA (`1cc5f0d2`) | Key Verified Offsets / Role |
|---|---|---|
| `AttackOrder` VTable | `0x03910E18` | `order + 0x08`: globally monotonic `uint32_t order_serial` (`[BattleCtx+0x9C]++` via `0x142FE82E0`); `+0x40`: `UnitRoot* target_root`; `+0x48`: building/gate/wall ptr (`nullptr` for field units); `+0x50`: missile weapon ptr. |
| `MoveOrder` VTable | `0x03912238` | `order + 0x08`: `order_serial`. Note: `MoveOrder` does not store a `queued` flag—once promoted to `queue_head`, a queued `MoveOrder` executes identically to a fresh RMB `MoveOrder`. |
| `MeleeAttackShortTask` VTable | `0x03AC6000` | Stored in `arena + 0x200` (`task_recs[task_count - 1].task`, count at `arena + 0x240`). Distinct from `RangedAttackShortTask` (`RVA 0x03AC5DC8`), cleanly distinguishing melee attacks from ranged fire even for hybrid units. |

### 2.3 Exact Battle Simulation Clock

- **`RVA 0x03D0F288`** (`_DAT_143d0f288`): `uint32_t` battle tick step = **`100 ms/tick` (10 Hz)**, verified in `UnitRoot::update` (`0x143023268`) and `Group + 0xCF0` seconds helper (`0x1430C0F58`). Because `order_queue_ticker` runs once per battle tick, summing `*global_tick_ms` automatically pauses when the battle is paused and scales accurately under `0.5x / 2x / 3x` speed.

### 2.4 Zero-Lag Per-Target Physical Contact Table (`Group + 0xCF0`)

Decompiled from `0x1430A6CC8` (soldier weapon-reach contact writer), `0x1430B4688` (per-tick swap & clear inside `Group::update` `0x1430C15EC`), and `0x1430B59AC` (lookup):

- `UnitRoot + 0x32F8` → `Group*`
- `Group + 0xD04`: `uint32_t count` (number of enemy units in physical weapon-reach contact **during this exact 100ms tick**)
- `Group + 0xD08`: `GroupContactEntry*` array (`16 bytes` per entry):
  ```cpp
  struct GroupContactEntry {
      void*    target_unit;     // +0x00  (exact enemy UnitRoot*)
      uint32_t engaged_members; // +0x08  (live count of our soldiers in physical contact)
      uint32_t engaged_ticks;   // +0x0C
  };
  ```
- **Why this eliminates P1 & P2 completely**: `0x1430B4688` swaps and clears this table **every single 100ms tick** using only real physical soldier contact (`dist <= r_a + r_b + weapon_reach`). There is **zero 1.5s–5.0s cooldown hysteresis**, and entries are keyed directly by `enemy UnitRoot*` with exact live `engaged_members` count!

### 2.5 Exact SC5 Sticky-Melee Root Cause & Native 3-Step Teardown

Static audit (`0x142F86F9C` `MeleeAttackShortTask::~dtor`, `0x142FAD620` `MoveShortTask`, `0x1432865CC` `MeleeSubtask`, `0x1430E6080` `member->vt+0x358`, `0x1430E6224` `member->vt+0x360`) proved why vanilla pull-outs stick in melee:

1. Destroying `MeleeAttackShortTask` alone does **not** immediately stop `Group + 0x8F0` (`GroupMeleeAttackOrder`) or `Group + 0x848` (`MeleeSubtask`).
2. While `MoveShortTask` computes its A* corridor (1–5 ticks), `MeleeSubtask` keeps pushing `member->vtable+0x358` (`0x1430E6080`), locking individual soldiers into `Member + 0x490` (`MeleeEngageOrder`).
3. **Native Fix (Hook 6 on `7000 ms` expiry)**: Synchronously invoke CA's own three teardown functions in exact order before marking `head_slot + 0x38 = 1`:
   1. `arena_clear(arena, 0)` (`RVA 0x02FA718C`) — destructs `MeleeAttackShortTask` in `UnitRoot + 0x2FA0`.
   2. `group_stop_reset(grp)` (`RVA 0x030B004C`) — destructs `Group + 0x8F0` (`GroupMeleeAttackOrder`) and `Group + 0x848` (`MeleeSubtask`).
   3. `group_member_stop(grp, 0)` (`RVA 0x030B5DF4`) — invokes `member->vtable+0x360` (`0x1430E6224`) on every soldier, immediately destroying `Member + 0x490` (`MeleeEngageOrder`).
   4. Set `*(head_slot + 0x38) = 1` → `g_orig_order_queue_ticker(queue_ctx)` natively destroys `AttackOrder` and pops to the queued `MoveOrder`. Combined with v4.1's `slot_reassign(param_2 = 1)`, rear ranks immediately become front ranks and pull away cleanly.

---

## 3. Anti-Pitfall Matrix (Design Verification)

| Pitfall / Edge Case | Hook 6 Native Guard | Offline Test Proof |
|---|---|---|
| Chase / approach time before impact | Only adds `dt_ms` when `eng_now >= min_eng` in `Group+0xCF0` | Test 7 (1): 120 chase ticks (`12s`) → `0 ms`, no pop |
| Wrong-target interception (`target_b != target_a`) | Exact pointer match `entry.target_unit == AttackOrder->target_root` | Test 7 (2): 100 ticks vs `target_b` → `0 ms`, no pop |
| Grazing straggler vs single-entity monster/lord | Adaptive threshold: `count <= 4 → 1`, `< 30 → 2`, `>= 30 → 3` | Test 7 (3a/3b): 2/48 cav ignored; 1/1 lord triggers at `7000 ms` |
| `melee=true` 1.5s–5.0s hysteresis lag | Bypasses `UnitRoot+0x3D22/0x3D2C/0x3D30`; reads zero-lag `Group+0xCF0` | Static RE proof (`0x1430B4688`) + Test 7 (4) |
| SC5 sticky melee gap | Synchronous `arena_clear → group_stop_reset → group_member_stop` | Test 7 (4b/4c/4d): exact 1→2→3 call order + pop |
| Plain non-Shift `AttackOrder` (`q_count == 1`) | Requires `q_count >= 2` AND next slot VTable `== MoveOrder` | Test 7 (5): 120 ticks → never pops |
| `Shift: Attack → Attack` | Next slot VTable check rejects `AttackOrder` | Test 7 (6): 100 ticks → never pops |
| Ranged attack / siege gate-wall attack | Requires `top_task VTable == MeleeAttackShortTask` AND `order+0x48 == nullptr` | Test 7 (7a/7b): both excluded |
| Manual RMB cancel mid-fight | Any non-melee-attack head wipes `(unit_root)` entry in `g_attack_cache` | Test 7 (8): 4s fight → RMB cancel → fresh attack needs full 7s |
| 2nd charge stale credit (`A1 → P1 → A2`) | Tracker keyed by `(unit_root, order_serial, target_root)`; cleared on pop | Test 7 (9): `A1` pops to `P1` preserving `A2→P2`; `A2` needs full fresh `7000 ms` |
| Runtime tuning & safe hot disable | `bsc_v4_set_attack_exit_ms(500..30000)` + flag bit 5 (`0x20`) | Test 7 (10): range guard + bit-5 toggle + custom `3000 ms` verified |

---

## 4. Offline Verification Results

Executed on `2026-12-27` with MinGW-w64 `g++ -O2 -std=c++17 -Wall -Wextra -Werror -static`:

- **Standalone Test Suite (`test_offline_v4_2.exe`)**: **`239 / 239` checks PASS**:
  - Test 1: PE fingerprint (`TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`) & **all 6 hook prologues** (`0x030BCB18`, `0x0328F664`, `0x032745F4`, `0x03272988`, `0x02F4B56C`, `0x03022EA8`) match `Warhammer3.exe` byte-for-byte.
  - Tests 2–6: All v4.1 sharp-turn, corner-commit, hairpin-jump, Stage-1, and airborne regression checks remain 100% green.
  - Test 7: All 10 Hook 6 anti-pitfall scenarios (including ring-buffer wrap `slot 39 → slot 0`) PASS.
  - Test 8: Hot toggle, 26-field (`208 B`) telemetry snapshot, and byte-exact 6-hook uninstall restoration PASS.
  - Test 9: Multi-threaded stress test (10 hot install/disable/enable/uninstall cycles under 4 concurrent threads, `28.1M+` concurrent calls including Hook 6) PASS.
- **DLL ABI Smoke (`verify_dll_exports_v4_2.py`)**: **PASS** — all 8 C ABI exports verified, PE guard cleanly rejected `python.exe` (`rc = -1`), `bsc_v4_set_attack_exit_ms` bounds verified, `sizeof(BscV4StatsSnapshot) == 208 B`.
- **DLL Import Audit (`objdump -p`)**: Imports **ONLY** `KERNEL32.dll` + Windows UCRT (`api-ms-win-crt-*`); zero third-party/MinGW runtime DLL dependencies.
- **Digests**:
  - `bsc_shift_fix_v4_2.cpp`: `11BBAB260CE1CFCDFB18DECC4FD78AECA226D1187FD98A405665773A06C86BF8`
  - Reference `bsc_shift_fix_v4_2_1cc5f0d2.dll` (local D: drive only): `A103EDF7BE42922EAD2760B8AA2CBFE57C0E2E081CB1761F0BB343AA3DB6C723`

---

## 5. Live-Test Discoveries & Refinements (`v4.2.1` → `v4.2.3` + `.pack` Candidate)

During live testing on `Warhammer3.exe` (`PID = 31228`), live read-only inspection + Ghidra verification immediately surfaced and resolved three real engine behaviors:

1. **`v4.2.1` — `AttackOrder + 0x48` Field-Unit Targeting Descriptor**:
   - Live slot inspection (`slot[22]` on 48-man cavalry `UnitRoot 0xF3E22ED0`) proved `order + 0x48` is NOT `nullptr` for field units—it points to a targeting descriptor object (`VT 0x03917108`), while `order + 0x40` IS the exact enemy `UnitRoot*` (`VT 0x03AC8400`) and `Member + 0x2E8 == UnitRoot*` (`Group + 0xCF0` never contains siege gates/walls). Removed the spurious `bldg_target == nullptr` check and widened `arena + 0x200` scan across all `0..task_cnt-1` slots.
2. **`v4.2.2` — `UnitRoot + 0x3C78` Autonomous Melee FSM 2-Tick Queue Wipe**:
   - Live queue history showed `l6_attack_exits_triggered` firing at exact `70` engaged ticks (`7.0s`), yet the queued `MoveOrder` vanished at `ticks = 2, c = 0` (`3/3` times).
   - Ghidra decompilation of `FUN_143021c9c` + `FUN_143023bc8` + `FUN_143002628` + `FUN_143026b90` proved why: manual RMB moves set `UnitRoot + 0x2F94/+0x2F95` (`queue_ctx + 0x2D1C = 0x0101`), causing `FUN_143021c9c` to fire CA's native `NewPlayerOrder` event (`0x1F58`) and transition `UnitRoot + 0x3C78` out of `AUTO_MELEE_COMBAT`. When popping `AttackOrder` natively, `0x143022EA8` cleared `+0x2D1C = 0`, leaving `+0x3C78` in melee-counterattack mode so `FUN_143002628` wiped `MoveOrder` via `FUN_142ff940c` at tick 2.
   - **Fix**: Write `*(uint16_t*)(queue_ctx + 0x2D1C) = 0x0101` immediately **after** `g_orig_order_queue_ticker` pops `AttackOrder` to `MoveOrder`. Live test immediately confirmed clean 7.0s pull-out (`l6_attack_engaged_ticks = 140`, `l6_attack_exits_triggered = 2`).
3. **`v4.2.3` — Seamless `Shift MOVE → ATTACK` Momentum Handoff (Eliminates Pre-Attack Stall)**:
   - User reported that units still paused/reformed before starting a queued `Shift: MOVE → ATTACK` (or `ATTACK1 → MOVE → ATTACK2`).
   - Ghidra decompilation of `FUN_143023e34` + `AttackOrder->vt[0x38]` (`0x1408CF5C0`, returns `0`) vs `MoveOrder->vt[0x38]` (`0x1408CF5E0`, returns `1`) proved vanilla cannot route-chain `MOVE → ATTACK`, forcing full deceleration and formation settling before starting `AttackOrder`.
   - **Fix**: Inside Hook 6 (toggleable via bit 6 `0x40`, tracked in `l6_move_to_attack_handoffs`), when `Slot[head] == MoveOrder` and `Slot[head+1] == AttackOrder`, hand off once the unit's active centroid enters `commit_r = clamp(speed * 1.35s, 7m, 13m)` (capped at `40%` of initial distance for short hops, `active_ticks >= 3`, and `dy < 5m` vertical wall guard) by clearing `MoveShortTask` and marking `MoveOrder` complete **without** stopping members. User confirmed live result: **"非常好"**.
4. **Self-Contained Steam `.pack` Packaging (`luaopen_bsc_native_shift` + PFH5 Builder)**:
   - Added thin native WH3 float32 Lua 5.1 entry (`luaopen_bsc_native_shift`) dynamically binding host `lua_*` symbols exported by `Warhammer3.exe` (`lua_pushnumber @ RVA 0x0183AC88` verified `movss [rax], xmm1`), pinning the DLL via `GET_MODULE_HANDLE_EX_FLAG_PIN`, and flushing per-unit caches on re-entry across consecutive battles.
   - Added pure ~121-line Lua 5.1 bootstrap loader (`pack_builder/better_shift_command_loader.lua`, zero legacy Lua reissue) and deterministic PFH5 builder (`pack_builder/build_native_pack.py`).
5. **Live Self-Contained `.pack` Verification & Multi-Version `BuildProfile` Architecture**:
   - **Live 2-Battle `.pack` Smoke Test (PASSED)**: Dropping `zzz_better_shift_command_steam.pack` directly into `Total War WARHAMMER III\data\` (with zero external injector) produced `bsc_native_shift_boot.log`:
     ```text
     [BSC] DLL materialized size=226816 sha256=0205fbe45b52707181802838fec36062f452b03f734aae67b49bad92c3da4603
     [BSC] ACTIVE version=2.0.0-native-1cc5f0d2 rc=0 (6 native hooks enabled)
     [BSC] ACTIVE version=2.0.0-native-1cc5f0d2 rc=0 (6 native hooks enabled)
     ```
     User confirmed across 2 consecutive battles: **"自动加载了，效果挺好的。"** (skip-rewrite on identical SHA256 + `GET_MODULE_HANDLE_EX_FLAG_PIN` + idempotent per-battle cache flush worked cleanly on Battle #2).
   - **Multi-Version `BuildProfile` Table + Automated Cross-Build Porter (`tools/port_new_wh3_build.py`)**: Refactored all 26 RVAs into `kBuildProfiles[]` with runtime `(TimeDateStamp, SizeOfImage)` matching (`bsc_v4_get_active_profile()` + Lua `profile()`, 10 exports total). `tools/port_new_wh3_build.py` locates all **26/26 RVAs** via 15 unique `.text` masked AOBs + call-graph/RIP-relative decoding (section-name-agnostic, immune to Denuvo `.tls$`/`.arch` renaming) and verifies **10/10 critical struct offsets** in ~1 second (`26/26` bit-for-bit match & `10/10` offset verification on `1cc5f0d2`).
   - Updated verification: **`257 / 257`** offline checks PASS + 10-export ABI smoke PASS + PFH5 round-trip verification PASS (`zzz_better_shift_command_steam.pack`, `916,194 B`, `SHA256 = 2f6fa66b...`, `bsc_native_shift.dll`, `227,840 B`, `SHA256 = 642f9d77...`).

### Integration Readiness & Honest Metric Boundary
- All self-contained `.pack` packaging, multi-battle auto-load, and multi-version `BuildProfile` prerequisites for `main` `v2.0.0` integration are **PASSED**.
- `GAMEPLAY_FIX_PROVEN` remains `false` in formal quantitative metrics until a paired vanilla vs patched PSS comparison is archived (live playtest qualitatively confirmed by user as **"非常好"** and **"自动加载了，效果挺好的。"**).
