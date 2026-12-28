# Better Shift Command Changelog

## v2.0.0 — 2026-12-28

Major architecture upgrade from the `v1.3.0` Lua order-reissue / 16-hook CorePath bridge to a **self-contained 6-hook Native Shift Engine** for **Total War: WARHAMMER III** (`Warhammer3.exe` `1cc5f0d2`, `TimeDateStamp = 0x6B12164D`, `SizeOfImage = 0x0FCEF000`).

### Highlights
- **Native Sharp-Turn Shift Fix (Hooks 1–5, inherited from frozen `bsc-native-v4.1-1cc5f0d2`)**:
  - Eliminates same-unit soldier crowding/folding on `>70°–180°` Shift bends by skipping CA's zero-radius Shift wedges, extrapolating unclamped parallel ranks with siege-wall rollback, committing corners cleanly at `12.0m` (zero corner stall), and triggering CA's native `slot_reassign(param_2=1)` once per sharp bend.
  - Preserves `0°–45°` smooth curving turns, ordinary RMB, airborne units, and special navmesh.
- **Native `Shift ATTACK → EXIT MOVE` 7.0s Single-Pass Pull-Out (Hook 6)**:
  - Tracks physical weapon-reach contact via `Group + 0xCF0` on the 10 Hz battle clock (`0x03D0F288`), strictly scoped per `(UnitRoot, order_serial, target_root)` — manual RMB cancels immediately and no auto-looping occurs.
  - Executes CA's native 3-step teardown (`arena_clear → group_stop_reset → group_member_stop`) + `queue_ctx + 0x2D1C = 0x0101` (`NewPlayerOrder 0x1F58`) to exit `UnitRoot + 0x3C78` melee FSM cleanly into the queued `MoveOrder`.
- **Seamless `Shift MOVE → ATTACK` Momentum Handoff (Hook 6)**:
  - Eliminates vanilla's 2–4s brake-and-reform stall before queued attacks (`AttackOrder->vt[0x38] == 0`) by handing off cleanly at `clamp(speed * 1.35s, 7m, 13m)` without stopping soldiers.
- **Self-Contained Steam `.pack` (`zzz_better_shift_command_steam.pack`)**:
  - Adds native WH3 float32 Lua 5.1 C-module export `luaopen_bsc_native_shift` (DLL pinned via `GET_MODULE_HANDLE_EX_FLAG_PIN`, idempotent per-battle cache flush) + ~121-line pure Lua bootstrapper (`src/native_shift/pack_builder/better_shift_command_loader.lua`), zero external injector, zero MinHook dependency.
- **Multi-Version `BuildProfile` Table & Automated Cross-Build Porter**:
  - All 26 RVAs stored in `kBuildProfiles[]` inside `src/native_shift/bsc_native_shift.cpp` (`bsc_v4_get_active_profile()` / Lua `profile()`, 10 exports total).
  - Added `src/native_shift/tools/port_new_wh3_build.py` (locates all 26/26 RVAs via `.text` masked AOBs + call-graph decoding and verifies 10/10 struct offsets in ~1s).
- **Legacy Lua Controller Retired**:
  - Moved `v1.3.0` active Lua reissue scripts (`src/better_shift_command.lua`, `source/better_shift_command.lua`, `r1_v3_*.lua`) to `archive/v1_3_0_corepath/` to prevent dual-writer conflicts.

### Verification & Status Flags
- Offline: `257/257` unit/simulation/MT checks PASS + 10-export ABI smoke PASS + PFH5 `.pack` round-trip PASS + `port_new_wh3_build.py` `26/26` RVAs & `10/10` offsets PASS.
- Live: Self-contained `zzz_better_shift_command_steam.pack` dropped into `data/` auto-materialized and ran cleanly across **2 consecutive battles** (`bsc_native_shift_boot.log`: `ACTIVE version=2.0.0-native-1cc5f0d2 rc=0` x2).
- Status: `SEARCH_CANDIDATE = true` | `ROOT_CAUSE_PROVEN = true` | `GAMEPLAY_FIX_PROVEN = false` *(formal paired vanilla-vs-patched PSS archive pending)*.

Detailed native engineering history is maintained in `docs/current/VERSION_CHANGELOG.md`, `docs/current/N1_R101_NATIVE_SHIFT_V4_1_CORNER_COMMIT_MILESTONE.md`, and `docs/current/N1_R102_SHIFT_ATTACK_EXIT_7S_DESIGN_AND_PROTOTYPE.md`.

---

## v1.3.0 — 2026-09-29

Formalizes the previous CorePath RC8 / Lua controller maintenance tree (now archived under `archive/v1_3_0_corepath/`):

- SC1–SC6 gameplay lineage inherited from v1.2.2;
- WH3 `6c104...` Native map (16 CorePath hooks + MinHook);
- corrected top-level Move VTable (`0x03910AA8`);
- hidden Transition Policy / future MCT profile interface;
- superseded by `v2.0.0` Native Shift Engine.
