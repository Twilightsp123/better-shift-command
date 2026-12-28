# Archived Legacy `v1.3.0` CorePath Lua Controller

This directory preserves the retired `v1.3.0` Lua order-reissue controller files previously located under `src/` and `source/`:

- `src/better_shift_command.lua`
- `src/better_shift_command_selfcontained.template.lua`
- `src/r1_v3_contacts.lua`
- `src/r1_v3_handoff.lua`
- `src/r1_v3_recovery.lua`
- `source/better_shift_command.lua`
- `source/fresh_engagement_gate.lua`
- `source/r1_v3_contacts.lua`
- `source/r1_v3_handoff.lua`
- `source/r1_v3_recovery.lua`

Per `docs/current/PRODUCT_CONTRACT.md`, `v2.0.0` retires Lua order re-issue completely in favor of the 6-hook native engine in `src/native_shift/`. These files are archived read-only for provenance and must NOT be packaged into `zzz_better_shift_command_steam.pack` alongside `src/native_shift/`.
