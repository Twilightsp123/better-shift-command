# BSC R100 — PSS clone diagnostics instead of another scheduler round (2026-11-29)

**R100 is a prototype observation route, not a gameplay fix.** SEARCH_CANDIDATE=false; ROOT_CAUSE_PROVEN=false; GAMEPLAY_FIX_PROVEN=false. Stop expanding scheduler call graphs.

## Concrete deliverable

The local R100 package contains a Windows PSS VA-clone backend, an owned-child synthetic integration self-test, a bounded clone-memory Root/Group/member extractor, raw reference-aware world-goal decoding, queue/task identity extraction and a temporal pairwise analyzer. Its executable entry points permit only owned synthetic children, not a game PID. The GitHub research branch contains the same PSS backend and small owned-child smoke test. Full extractor, fixtures and offline tests are delivered in the local archive; they are not represented as a Windows-validated game collector.

Microsoft documents PSS_CAPTURE_VA_CLONE and PSS_QUERY_VA_CLONE_INFORMATION: https://learn.microsoft.com/en-us/windows/win32/api/processsnapshot/ne-processsnapshot-pss_capture_flags and https://learn.microsoft.com/en-us/windows/win32/api/processsnapshot/ns-processsnapshot-pss_va_clone_information . The backend opens a source with QUERY_INFORMATION, CREATE_PROCESS and VM_READ only; traverses only committed readable MEM_PRIVATE regions of the clone; rejects partial reads; frees the snapshot. No remote memory write, no native Hook, no game invocation, no full memory dump, no privilege elevation.

## Verified and blocked

- Exact private original WH3 SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: 46/46 instruction bytes and LLVM starts in 16 scopes, 3/3 constructor vtable LEA targets, 4/4 relative call destinations.
- 29/29 local synthetic extraction/analysis tests pass. They cover wrong vtable, stale roster/identity, invalid ring/alias, bad reference, local/world coordinates, simultaneous spacing and temporal order. They do not establish actual gameplay.
- The real original code writes persistent goal XYZ and reference pointer separately (0x0311E6CA and 0x0311E6E8); a clone may preserve an internally mid-update state. A snapshot does not imply an engine Tick, route generation, or live object validity. Structural checks reject obvious inconsistencies; remaining ambiguity is reported, never silently converted to proof.
- Actual Windows execution: not available in the local Linux environment. The isolated smoke test must run before any consideration of real WH3 capture. Even a Windows PASS establishes only the copy-on-write isolation test on the owned synthetic child, not game safety, data completeness or PSS overhead under WH3 load. No user game session requested or consumed.
- R99 conditional queue rebuild H99 is not observed by these snapshots; a changed serial or queue alone cannot prove branch execution. All reports retain unknown branch execution, unknown route-leg generation and false root-cause flags.

## Finite gate

A successful owned-child Windows clone smoke test is required first. The full owned-child synthetic extractor self-test must then pass; if clone semantics or latency cannot support an interpretable record, stop this route. Only after acquisition and compatibility review should one combined game observation session be considered. It must capture the same battle/unit across controlled movement cases, distinguish goal-space vs physical-space proximity and actual displacement directions, and retain all failed/missing/ambiguous frames. The second permitted user game session remains the final narrowly justified patch comparison, not another baseline. No more upstream scheduler exploration. No claim of a playable mod or guaranteed completion date.

R99 history is bundled locally; no commercial game EXE distributed.
