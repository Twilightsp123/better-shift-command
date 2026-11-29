# BSC Native Shift Behavior Patch — corrected implementation plan (9.0.3)

**2026-11-29 R100 finite gate:** replace unbounded scheduler reverse engineering with a PSS clone prototype and a Windows owned-child isolation test. Do not collect from WH3 until the full synthetic extractor passes and acquisition/overhead/compatibility are reviewed. Clone consistency is not engine-Tick synchronization. [R100](N1_R100_PSS_CLONE_DIAGNOSTIC_PROTOTYPE_20261129.md).

**2026-11-29 R99 止损与实际完成条件：** 不再安排新的调度器上游枚举轮次。R99 已有构造序号及 ring/alias 身份校验，并找到调度前原生重建和状态交接的可证伪条件。此处静态研究仍不足以决定修补。首先检查既有可信动态记录是否有与当前EXE兼容的同成员 world goal/phase/position 证据（旧 V3 原始日志目前未取得）；若无，只允许在安全采样/ABI/生命周期通过后使用一次综合诊断，确认/排除 H99 并区分目标生成、相位、运动三类分歧。第二次仅给通过安全审核的可逆局部补丁做同场景验证。任何未通过门槛或无法取得动态证据的情况明确 BLOCKED，不能继续用更多RVA替代因果，不能预先保证修复轮数或日期。见 [R99](N1_R99_SLOT_SERIAL_NATIVE_QUEUE_TRANSITION_20261129.md)。


**2026-11-20 R98 S1 调度所有者更新：** 之前缺少的具体短任务执行者已在原版 EXE 中静态闭合：`Root+0x2FA0` arena/queue slot→task 16B记录→`0x03048624`→shortTask vtable+0x10；任务结束的条件性回收已确认。**停止重复寻找 `0x02F5B1E4` 的 E8 / 其它裸 `FF 50 10`。** 下个有限审计只对 `0x0304874C` 的一个原生外层更新路径验证线程/对象排他及可供同一 MOVE slot 与 task 的真实 route generation；仍缺则停止 Hook 设计，不消耗用户实机机会，转向已知 world-goal/成员阶段首个分歧的离线证伪。至少 Group/member 存活保护与安全 Win64 ABI 验证前不安装 Hook，不破坏 CA Shift/RMB/ATTACK。见 [R98](N1_R98_TYPED_SHORTTASK_ARENA_DISPATCH_20261120.md)。


**2026-11-20 R97 最新执行前置条件：** shortTask 构造后 vtable+0x08 是 no-op，不能当任务执行线程挂点；真正 vtable+0x10 callback `0x02F5B1E4` 的有类型调度调用者未知。构造期 `task+0x7D==0` 条件下可直接从当时的 Root+0x32F8 读 Group 并启动 B 分发，回调时又晚绑定 Group；task+0x80 可变 slot+0xA0 字段必须有真实 route/slot incarnation 证据才可用于同实例。**R98 唯一范围：从具体 shortTask vtable+0x10 反追一个确切的 scheduler/容器及其线程/对象寿命，证明来源和 generation；只有 `FF 50 10` 字节绝不够**。失败即按停止规则止损，不增加实机测试机会、不装 Hook、不改原生队列或物理积分器。见 [R97](N1_R97_SHORTTASK_DISPATCH_GENERATION_BOUNDARY_20261120.md)。


**2026-11-17 R96 下一有限任务与测试门槛：** 真实 queued MOVE slot 创建分支跳过 `0x03032C48` 即时 Group 操作；本地 Root 的集团重建/路线配置/A发包不能替代 queued shortTask。将静态观测候选优先定位到 **`0x02F5B1E4` 的有类型任务所有者/上游调度**：必须证明 callback 期间 task/Group/member 的生存期、工作线程排他以及可从原生字段/事件序列确定的 slot/route generation。无一项时 `S1_SAFE_LIVE_SNAPSHOT=BLOCKED`，不得发实机测试或挂 Hook；不得把自定义 epoch 填进 JSON 当作引擎证据。再以 R95 world goal 和 R86同时刻间距定位首个成员分歧；未满足 SEARCH_CANDIDATE 不发 gameplay patch。两次实机机会总上限不变。详见 [R96](N1_R96_QUEUED_OWNER_SAMPLING_BOUNDARY_20261117.md)。


**2026-11-17 R95 验收更新：** S2 两种空间记录的世界目标公式已通过原始 EXE 静态核验：导航 ref record+0x10 / Packet ref record+0x18；实际矩阵 T 在 ref+0x18/1C/20，3×3 basis 在 ref+0x38..58。未来同单位世界目标对比必须先正确按类型转换并对齐 reference epoch；R95 离线解析器只接收既有记录，不读取游戏进程。**下一唯一路线 R96：证明一个持有合法 Root/Group/member 生命周期且可绑定 queued Shift route generation 的原生所有者阶段**；没有它就不能安全取得同 Tick 数据，也不能宣称根因。R94 对象池 ABA 阻断仍在，两次实机机会制度不变。禁止 Lua 重发 MOVE、异步后台遍历成员或盲 Hook。详见 [R95](N1_R95_S2_REFERENCE_AFFINE_WORLD_GOAL_20261117.md)。


**2026-11-10 R94 S1 结构判据明确但上线门槛阻断：** 可在稳定构造路径检查 Root+0x32F8↔Group+0xA10 与 Group+0x24/0x28↔member+0x300，Root+0x184/0x188 成员列表；Group 先回收旧节点再从同池复用、最后发布，并存在有门槛的 member+0x300 清理，所以绝不允许仅靠后台双读指针实现无锁观测。**R95 前置工作：找具备真实线程所有权/安全生命周期的原生发布后同步采样窗口，可靠绑定原生 Shift task/route generation；否则继续离线 S2 reference-aware world goal 静态解析，不让用户测试。** 继续遵守总计2次实机测试上限和 no Lua re-MOVE/no unsafe Hook。见 [R94](N1_R94_ROOT_GROUP_MEMBER_IDENTITY_ABA_20261110.md)。


**2026-11-06 R93 实施先决条件更新：** R92 的 S3 静态任务已找到可只读判别的精确 A/B 模式字段 `Group+0x10→C+0x440→G+0x150→Q+0x28`，谓词为 {0,3,5}，成员 Packet 侧读取同类路径；两类 packet-XYZ writer 设置 `member+0x108 & 0x02`，积分器相应跳过正常 XYZ，另有可清位的 virtual+0xF0。**下一步不可直接发 gameplay patch**。先完成 S1 稳定 Root/Group/member 身份和生存期、S2 reference-aware 世界目标。可信时序下比较 Group C/mode 与 member C/mode，并检查 flag 是否在同一任务中变化，不能靠静态字节臆断竞争。最多两次用户实机机会制度不变。详见 [R93](N1_R93_GROUP_MODE_AND_PACKET_MOTOR_GATE_20261106.md)。


**2026-11-05 R92 优先级已改：**不再重复追 R91 接触订阅者或扩大 `member+0x738` 扫描。下一步必须先离线补齐 S1 Root/Group/member 安全只读枚举、S2 带参考框架的 world goal 解析、S3 A/B 分支与物理 XYZ 两类写者的前置条件；三项未通过不得要求用户实机。随后只造一次能同时采集 route / goal / phase / motor / spacing 的可复用只读观测器；最多一次基线场景组合和一次带补丁对比。补丁具体层按首个分歧 H1/H2/H3/H4 选定，不全局改物理积分器/队列/停止单位。详见 [R92 Strategy Pivot](N1_R92_CAUSAL_TRIAGE_PIVOT_20261105.md)。

**2026-11-01 R91 N1 路线修正：** 从 P+0x1D8 接收器证明了条件即时/暂存 0x38 字节记录与独立回放；订阅者 +0x10 判别在两个路径的调用门槛不同。未得到有类型实际订阅者注册、跨Tick 排队时序或同成员运动字段写入，故 **终止没有类型依据的事件广播扫描**。下一研究优先同一 UnitRoot/Shift 路段下不同成员的 world goal/steering 阶段/转向曲率与物理积分关联，避免用 Lua MOVE 替代原生 Shift；严禁全局修改速度/目标或未经 ABI 认证的 Hook。见 [R91](N1_R91_IMMEDIATE_PENDING_CONTACT_DISPATCH_20261101.md)。

**2026-11-01 R90 N1 实施门槛：** 已找到 `0x02D98420` C 构造 self→栈描述符→G/K→child/config+0x138→Root+0x38→member+0x58 的有条件数据流与具体 Root setter `0x0300C9D1`。这是**静态原生构造来源证明**，不是实际 Shift 当帧的成员 motion 机制。下一阶段只跟一条有明确注册/对象类型的 `0x02DD0763` 订阅者；缺少同一 member 实例的 pending/XYZ/目标字段写入时止损事件分发路线，转到原生阵型阶段同步、转向速度/半径与世界目标分发。不要 Hook 或 gameplay patch。见 [R90](N1_R90_CONSTRUCTOR_CONTEXT_PROVENANCE_20261101.md)。

**2026-11-01 R89 N1 状态追加：** P 宿主候选的 `C+0x440→G+0xF0→P+0x1D8` 构造链和 `vtable+0x10→0x02DD06F0` 订阅者分发已静态验证。接下来只允许有界补齐 `member+0x58` 的 C 类型身份，再审计一个具体订阅者到同成员运动字段的因果边；不能证明则止损接触事件路线，回归原生阵型转向相位/世界目标协调。尚无可安全安装的原生修复点。见 [R89](N1_R89_TYPED_CONTACT_RECEIVER_CONSTRUCTOR_CHAIN_20261101.md)。

**2026-10-10 product correction is binding:** [PRODUCT_CAUSE_CORRECTION_20261010.md](PRODUCT_CAUSE_CORRECTION_20261010.md). The vanilla Shift MOVE defect is **within-unit model arrival/turn desynchronization and mutual crowding at route corners**, *not* a proven whole-unit stop at intermediate MOVE waypoints. The MOVE→ATTACK stop in prior BSC runs is attributed to the **legacy Lua Controller**, not a demonstrated vanilla engine flaw.

**Exact research EXE:** user-provided 9.0.3-labelled `Warhammer3.exe` SHA256 `518c4f292f275142df13b96b9db704a3db7b4870b2c519df83d850596ecc822a`; version resource not independently authenticated. 9.0.2 RVAs are historical; current 9.0.3 addresses are research evidence, not patch-authorized ABI.

## Stage 0 — Preserve and correct scope — DONE for documents

- Freeze H8 reference `e711e716f2411599d75184618fc1ee5cb85bcd54` and `docs/past_doc`.
- Reject "Native Transition Owner", new BSC queue/executor, Lua canonical reissue and debt-based fixes.
- Correct former 9.0.3 N1 *braking-first* research plan. Retain ring pop, task state, special MOVE state transfer and route-geometry findings as valid **code-level background**, not proven explanation of the user's crowding report.

## Stage 1 — N1: reverse formation/model-level native behavior — ACTIVE

**2026-10-10 V3 evidence gate correction:** The existence of within-unit crowding during a *progressive* original Shift turn is now proven by real game member trajectories. The confirmed user behavior is not a bad instantaneous 180° command: CA already steers through gradual bends. Do not waste more work requiring geometrically matched ordinary RMB/Shift paths for defect recognition. The remaining N1 obligation is narrower: trace the actual V3 hit MOVE worker `0x03025D70` -> route config `0x0301287C` / task `0x02F2C734` to the true group/member steering consumers; the independently audited `0x0302DB44→0x030D5490` route had 0 hits in that real capture. Then select a reversible original group target/phase/avoidance predicate, preserve CA's bend sequence, and judge efficacy only by same-Shift pre/post measurements. See [N1_903_PROGRESSIVE_SHIFT_TURN_REAL_BASELINE.md](N1_903_PROGRESSIVE_SHIFT_TURN_REAL_BASELINE.md).


### Workstream N1-A — unit-to-model command/dataflow

Trace original **queued UnitRoot MOVE route leg** into (1) unit formation target/origin/heading, (2) model/slot target distribution and per-soldier movement state, (3) model-specific arrival/turn/next-leg updates, (4) group synchronization and collision response.

Use the actual 9.0.3 EXE; reconstruct x64 object pointer provenance, aliasing, per-entity membership, writers, readers and virtual consumers. Do not resurrect retracted Entity+0x18 MovementComponent layout. The unit-level order ring is already partly mapped but may be several layers above the actual bug.

### Workstream N1-B — distinguish common order versus independent model arrival

**P0 causal question (user clarified):** Can WH3 apply *one common Shift MOVE command* but let individual models independently mark the current waypoint reached / switch to the next leg? If so the first native change target is a **unit/formation-level leg promotion decision**, not a new command-issuance mechanism. Check this before searching for soldiers receiving different Shift commands. An alternative is a globally updated leg with asynchronous slot target/steering effects: explicitly falsify the independent-arrival hypothesis when evidence contradicts it. See [N1_903_SHARED_ORDER_GROUP_ARRIVAL_HYPOTHESIS.md](N1_903_SHARED_ORDER_GROUP_ARRIVAL_HYPOTHESIS.md).

**Do not assume the group should wait for all soldiers.** A bounded group passage criterion can trigger coherent phase change once; a single distant outlier must not trigger wholesale early turning. No guessed arrival radius, threshold tuning or new controller until real original producer/writer xrefs are verified.

### Workstream N1-B — divergence and coordination

Find which *original instruction condition* lets model A turn/change target while model B of the same unit is still executing the prior segment, OR find native group-wide route target changes that are spatially asymmetric. Distinguish per-soldier waypoint arrival from formation-slot target updates and collision/avoidance responses. The model-level root cause is OPEN and may be multiple interacting mechanisms.

Compare native unit-centroid/order timing with soldier pose and relative motion. Do not assume individual models each own an independent high-level Shift command queue. Record disassembly, control-flow graph, evidence grade and disconfirming cases.

### Workstream N1-C — old Lua regression isolation

Review H8 native ATTACK rollback/reassert path as a **BSC-introduced MOVE→ATTACK pause**. New Native mode will not issue/cancel old Lua movement/attack commands. Verify original generic ATTACK is capable of activation (already has static evidence), but do not invest in vanilla ATTACK braking Hook absent independent evidence.

### Required N1 output and pass

- Exact binary/ABI ledger for unit route → formation slots → soldier steering/arrival/turn → native group policy.
- A diagram showing the first divergent point in **same unit's soldier models**, not merely queue head.
- Proof that a localized original native condition could reduce crowding while preserving nav/collision/lifetime, OR explicit no-go if no such site exists.
- Candidate list marked **SEARCH / STATIC / WINDOWS / WH3**, unknowns never promoted to "verified fix".
- No engine-memory writes; old Lua H8 and historical map untouched.

## Stage 2 — N2: minimal formation-transition algorithm contract

If N1 identifies a safe policy boundary:
- Define exact per-model or group-level preconditions and original decision delta; preserve all original queue objects, motion solver and steering.
- Avoid a rigid all-models-present barrier that deadlocks on slow/blocked soldiers. Preserve curved geometry, realistic turn speed, path bend fidelity, unit shape and recovery.
- Specify branch invariants and negative controls (ordinary RMB, attack, stop/cancel, entity deaths, formation change, short legs, 90/135/180 turn).
- If patch requires rebuilding soldier collision/pathfinding or a parallel planner, **NO-GO** for minimal patch.

## Stage 3 — N3: offline evidence-derived differential tests

Use dataflow extracted from **real original functions**, with synthetic counterexample fixtures representing per-model asynchronous arrival, early turning, crowding, lagging model, blocked model, formation change and queued next leg. Establish expected behavior of *proven native predicate only*.

Track: original order identity, slot/target assignment, model-relative headings and spacing, native lifecycle and no double-trigger. Passing a mathematical route model is **not** proof of WH3 physical gameplay.

## Stage 4 — N4: exact-build in-process Native patch

Only after N1–N3 pass: guarded, reversible and narrowly scoped local patch at proven original function(s) in runtime memory. WH3 still handles orders, per-soldier movement, formation solver, physics/avoidance and combat.

Retire/disable old Lua active controller/reissue in new mode; Lua settings/diagnostics only. Do **not** automatically inherit legacy 16-Hook native-issuer bootstrap. Scope Hook count to the actually proven patch sites.

## Stage 5 — Hook reliability (parallel prerequisite)

Resolve legacy `MH_ERROR_MEMORY_ALLOC` using bounded isolated Win64 allocator/proximity instrumentation, exact build SHA/byte guards and partial install failure/cleanup, no unbounded retry. Process exit and disable safety must be demonstrated.

## Stage 6 — one consolidated WH3 gameplay acceptance

After static/offline/Windows evidence and packaging: test **within-unit soldier heading spread and mutual crowding** through straight, 90°,135°,180°, short zigzags, terrain, multiple units, formation changes and order REPLACE/HALT. Separately verify **no BSC Lua MOVE→ATTACK rollback** with normal ATTACK. Include ATTACK→EXIT route only if implemented with proven native semantics.

Deliver complete source, build recipe, DLL, normal+DEBUG PACK, hash manifest and explicit STATIC/OFFLINE/WINDOWS/WH3 status. No Steam publish before in-game acceptance.

## Immediate action

**Stop treating native terminal-braking/desired-speed or 0x0311F8CB geometry early exit as the primary suspected defect.** Start at per-soldier destination/formation-slot producer/consumer xrefs and prove how a single Shift MOVE leg is assigned to individual models. Use past native state/queue work only to bridge from a unit's original command to soldier-level movement. Distinguish H8 Lua ATTACK pause and leave native attack code alone unless new evidence requires it.


## 2026-10-24 R74 bounded decision

Type-checked old Group membership detach, Group vector mutation, late publish of new Group, and B2 sender rereads are STATIC. Next R75: determine whether native task scheduling can actually overlap one old B2 sender with a Group rebuild; otherwise mark roster race causal theory BLOCKED/DEPRIORITIZED and return to world-goal/Steering/integrator continuity. Never force synchronization or introduce a new scheduler based only on synthetic interleaving.


## 2026-10-26 R75 bounded conclusion / R76 next

Do not continue same Group roster pointer/count scans without new task scheduling evidence. R75 confirms independent original E8 parent ownership but cannot connect sender and rebuild to same Group generation or overlapping worker-thread windows. Roster race theory is BLOCKED/DEPRIORITIZED. R76 priority shifts to same member's reference-aware world goal/Steering vs integrator and near-neighbor response: seek a falsifiable original decision discriminating normal curved-turn speed differences from erroneous opposite member motion. Still no live Hook authorization, alternative Lua queue, gameplay patch or main changes.


## 2026-10-26 R76 to R77 decision

Next priority is NOT Group roster or a guessed speed threshold. Verify exact same-member Steering postprocessing 0x0308D830 / original goal direction into the pending displacement accumulator member+0x13C/+0x144, with typed producer/consumer conditions. Separate legitimate per-member movement phase differences from actually erroneous target discontinuity. If static chain fails to connect, record a bounded NO-GO; do not install game Hook or replace Shift queue.


## 2026-10-27 R77 / R78 formation-motion causal revision

The task is not to find a native 'crowding action'; it is to explain multi-member spatial interference while CA owns the original Shift queue/pathfinding. R77 on current EXE proves conditional A fanout member[i] → 48-byte record[i] but disproves treating fixed slot identity as sufficient explanation (rigid continuous turning preserves clearance). R78 must trace record→packet→member final world goal, and establish actual queued Shift strategy/branch before considering one-time turn-continuity changes. Analyze simultaneous nearest-neighbor distances and turn-phase lag rather than mere segment intersections; no blind per-tick target remap, Lua reissue or global steering threshold patches.


## 2026-10-27 R78 correction / R79 next

Do not equate Group A record[i] with a final persistent motor navigation target. R78 shows reference-aware A Packet member-local adjustment and mode-based direct member XYZ position writes. Next bounded R79 target: type-bind callers of actual navigation goal setter 0x0311E5DC writing member+0x1E0/+0x1F0, and connect to original queued Shift MOVE instance. Then evaluate group-level turn-phase mismatch and neighbor clearance, not a blind one-shot slot remap. No live Hook, no Lua scheduler or main modification.


## 2026-10-27 R79 / R80 causal boundary

The persistent member goal has genuine typed producer: member-local state handler 0x03072EB8 -> 0x03076F64 -> staged target +0x838/+0x850 -> setter 0x0311E5DC -> +0x1E0/+0x1F0. The latter setter can conditionally skip or clear auxiliary state but always copies data on its normal path even under small xyz differences. This path has NO established original queued Shift task generation identity or abnormal spatial group trajectory. R80 should trace 0x0311F34C to specific route/controller owner and original MOVE task before any group motion remediation; no blind A slot mapping or fixed angle changes.


## 2026-10-27 R80 → R81 precise causal boundary

R80 types 0x0311F34C as a per-member controller+0x718 goal candidate builder, using a per-member reference input+0x910 and controller option+0x20→+0xA0 to select among manager special, candidate reference+0x80, or fallback query. Its link-cursor+0x28/+0x30 can advance conditionally after identity/direction tests. **Cannot attach candidate ID to original queued Shift generation**; member context+0x720 and UnitRoot+0x38 alias are unproven. R81 only seeks concrete writers/constructors for these candidate source fields, then either closes original MOVE task provenance or records UNKNOWN. No game Hook or blind member synchronization.


## 2026-10-27 R81 to R82 context owner stop gate

Member original constructor copies `[member+0x58]` into controller header member+0x718 and +0x720, with +0x738 initially NULL. Its candidate input member+0x910 is initialized with XYZ and a NULL reference +0x920. R80 per-member selector dereferences controller+0x20/+0xA0 only under relevant status gates. Other apparent +0x910 writers originate via *different context manager type*, not a member update. **R82 sole priority:** type-bind `member+0x58` provenance to actual UnitRoot+0x38 queued MOVE task identity; otherwise record UNKNOWN rather than keep scanning same offsets. No new playable patch or Lua scheduler.


## R82 to R83 typed constructor continuity test (2026-10-27)

Root context field provenance has been closed only at constructor time. Member spawned via 0x03012F44 receives `[Root+0x38]` at +0x58, +0x718 and +0x720; Group created via 0x030209EC records `[Root+0x38]` at +0x10 and back-reference Root at +0xA10. R83 must check specific write/rebind sites and whether a live member's context survives changes of Root's shared context without outdated alias. Original queued Shift slot/shortTask and route generation remain unbound; no Hook or movement patch permitted.


## 2026-10-27 R83 / R84 motion causality redirection

Root+0x38 context copied during member/Group construction is not a MOVE slot or route generation ID. R83 bounded typed writer searches in known command, rebuild and local member paths found no proven *direct* runtime Root-context or member controller+0x720 replacement; separate-object same-offset writers were excluded. Do not endlessly expand root field scans and do not force equality across soldiers: this cannot repair emergent spatial crowding without actual goal/phase/trajectory causal linkage. **R84 sole native direction:** member-local controller pointer at member+0x738 (controller+0x20), its specifically typed runtime assignment and selector+0xA0 use. If task epoch bridge remains unproved, maintain STOP/UNKNOWN and prioritize multi-member geometry rather than speculative engine flag edits.


## 2026-10-27 R84/R85 stop gate

The R80–R84 typed member candidate controller pointer `member+0x738` is readable, consumed by the candidate selector, and passed into an associated-object state routine. The bounded selector 0x0311F34C does not directly assign controller+0x20 (7 reads, 0 writes). Same-numbered stores in other object types were excluded. **R85 only seek a typed actual same-member pointer writer / owner function; if not established in one bounded audit, freeze the pointer-generation hypothesis rather than resume offset census.** Actual SHIFT crowding remains an emergent multi-model motion issue: next fallback priority is simultaneous world-goal trajectories, phase lag and nearest-neighbor clearance, not guessed flags/Hungarian patches. No Hook or new Lua scheduler.


## 2026-10-27 R85 stop / R86 crowding-causality focus

R85 bounded type review disconfirms a tempting indirect +0x738 write as member candidate setter: the RDX-owned different object field is a capacity/count/array header of 24-byte records. No ordinary-member runtime pointer assignment is proved, despite typed reads in candidate builder and ordinary member virtual+0x4A0. STOP the repeated member+0x738 same-offset census unless concrete same-object provenance emerges. **R86 must instead analyze emergent multi-model spatial interference**: simultaneous min neighbor clearance, turn phase lag, world-frame resolved navigation goals and formation inner/outer curvature. Compare gradual arcs with synthetic negatives; do not turn a geometry fixture into a playable patch or remove original Shift queue/avoidance.


## 2026-10-30 R86 -> R87: restore group-level motion-causality focus

Do not resume R80-R85 same-offset writer scans without a new actual typed origin. Analyze spatial crowding as members' same-time position relations, not engine action state or geometry crossing alone. R86 introduces exact pairwise closest approach under explicit piecewise-linear sample interpolation and separates spatial path crossings from the times actors traverse the crossings; reference-frame world goal resolution, physical member displacement +0x13C/+0x140/+0x144 and conditional Steering/Integrator are pinned to the current user EXE. R87 only investigate a legitimately safe, type-specific same-unit multi-member observation boundary or existing historical source for synchronized member position/goal/phase comparison, requiring stable member identity, UnitRoot/queued MOVE task generation and shared timebase. If those cannot be proven, preserve UNKNOWN, do not force Hook or ask user to re-prove already confirmed vanilla crowding. No native gameplay patch on these synthetic results.


## 2026-10-30 R87 → R88 motor-causality stop gate

The problem is emergent same-formation spatial crowding, not a native action. R86's same-time spatial clearance remains the analysis model. R87 newly separates (A) conditional neighbor candidate choice and contact payload virtual handoff, (B) the member integrator's intrinsic heading-dependent X/Z and velocity-dependent XYZ pending-delta writes, and (C) guarded physical XYZ accumulation. The member Tick post-Steering 0x0308D830 goal-helper is also subject to rare state and other gates. **R88 bounded one receiver only:** type-identify 0x03085114's +0x1D8 virtual+0x10 recipient and seek an actual same-member pending/XYZ data edge; if absent, stop treating this callback as direct motor writer. Do not install unsafe Tick Hook, change whole-game RMB motion integrator, remap group targets, override CA Shift or ask user to re-prove vanilla crowding. No gameplay patch authorized.
