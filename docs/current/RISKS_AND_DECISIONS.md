# Open Issues, Evidence Grades and Decision Log

**2026-11-29 R100:** PSS private-page clone may reduce live traversal hazards, but a snapshot can preserve partially committed goal XYZ/reference state; a pointer, serial or snapshot cannot prove route-leg identity. No game PID CLI, Hook, memory writes, dumps, or elevated privileges. H99 remains unobserved. [R100](N1_R100_PSS_CLONE_DIAGNOSTIC_PROTOTYPE_20261129.md).

**2026-11-29 R99 强制停止调度器支线：** Root 外层两个函数的5个真实 E8 调用并不证明唯一线程或成员寿命。`slot+0x08` 是特定基础构造路径下由 G+0x9C DWORD 自增分配的旧值，不能当作全局唯一线程安全 ID 或 route-leg generation；task+0x80 仍是可变别名。`Root+0x288` 的 ring 与 alias `Root+0x340+0x120*i`、entry+0x118、MOVE vtable/序号/上下文的联合检查可排除部分旧槽位误归属，不能自动授权采样。`0x03049440` 调度前的有条件清队列、原生 append 与另一路状态交接必须分开；未证实际 Shift 命中，不能强制禁止原生恢复/交接。H99：仅当同实例观测发现这类重构/交接先于 world goal/phase 异常时才升级候选，否则排除。见 [R99](N1_R99_SLOT_SERIAL_NATIVE_QUEUE_TRANSITION_20261129.md)。


**2026-11-20 R98 原生调度器真正类型化（决策）：** R97 对 `0x02F5B1E4` 的 E8 直接扫描为0是正常的：当前确切执行者 `0x03048624` 通过 `CALL [task_vptr+0x10]` 间接调用。构造时 `Root+0x280=&Root+0x2FA0`，QueueEntry+0x10、MOVE_slot+0x18、0xA8 shortTask 分配与 `Root update 0x03048880` 都指向同一 arena。`arena+0x200+0x10*i` 是 16B 分配记录，`arena+0x240` 是记录数；栈尾任务走+0x10，其余走+0x18，具体 shortTask +0x18 是 no-op。task+0x18 完成后可由 0x03048692→0x02F54D58 清退。**`arena+0x250/+0x251/+0x254` 只是本局部代码的状态字节，不能凭此认定多线程锁、Group pin、Shift route generation 或安全 Hook**；R94 池化 Group ABA/ R97 task+0x80 可变别名风险不变。见 [R98](N1_R98_TYPED_SHORTTASK_ARENA_DISPATCH_20261120.md)。


**R97 新增所有权边界（2026-11-20）：** 任务构造末 `0x0302B1E2 JMP [vptr+0x08]` 只跳到具体短任务 vtable+0x08=`0x008D3C60 RET`，绝不是可安全观察 callback 的 scheduler；vtable+0x10=`0x02F5B1E4` 真执行阶段仍缺调用者身份和线程所有权。`task+0x80` 只持有 `&MOVE_slot+0xA0`，`0x02F53FDC` 延迟解引用，且仅当字段地址为 NULL 才用 task+0x98 fallback（字段内容 NULL 不 fallback）。`task+0x7D==0` 的构造分支已可能读取当前 Root+0x32F8 并发 B 路线，回调再次读取同 Group 字段；两个时间点没有证明同代。**决策：不能把 task+0x80 或 arena+0x240 当 route generation，也不能通过自填 epoch、双读地址或 Derpy Tick Hook 获得生存期授权。** 见 [R97](N1_R97_SHORTTASK_DISPATCH_GENERATION_BOUNDARY_20261120.md)。


**2026-11-17 R96 S1 观测入口选择决策：** `0x030374CC` queued slot 创建分支 `0x030377ED` 跳过同函数中 `0x03037A69→0x03032C48` 的即时 Group 操作，故 **不能把后者作为唯一 queued Shift 入队观测入口**。MOVE slot vtable +0x08→0x0302AE74 条件生成 shortTask（Root 保存 task+8），该任务虚表 +0x10→0x02F5B1E4，在 `0x02F5B3F9` 直接读取当时 Root+0x32F8 Group 再 A/B 分派（R35已有晚绑定事实）。`0x03032C48` 则在自己的调用栈中重建 Group、配置路线、调用 A fanout，但不证明等于 queued Shift 回调。**仍没有 Group incarnation/route generation、线程所有权、锁和完整快照生存期证据；禁止部署异步成员轮询或未经授权的 Hook。** [R96](N1_R96_QUEUED_OWNER_SAMPLING_BOUNDARY_20261117.md)。


**2026-11-17 R95 参考框架真实性约束（新 DECISION）：** 成员持久 goal `member+0x1E0/+0x1F0` 经 `0x03121F54` 读取 `record+0x10` reference，Packet 经 `0x0312214C` 读取另一个 record+0x18 reference；二者若非 NULL，向 `0x02F3D668` 传 `reference+0x18` 的 3x3 与平移矩阵，故不同 local 可能同 world，相同 local 可能不同 world。**禁止只比较 local goal 判定成员目标分歧**；必须同时采样 reference *内容* 与其时间代际，指针相等并不确保矩阵未变化。R94 已证池化 Group ABA，脱离 engine-owned 生命周期窗口的读内存不授权；本轮没有实机 Shift 因果或补丁证据。见 [R95](N1_R95_S2_REFERENCE_AFFINE_WORLD_GOAL_20261117.md)。


**2026-11-10 R94 S1 生命周期阻断（决定）：** Group 由 Root `0x030209EC` 的对象池路径产生：先 `0x03020A0A→0x0301E8B0→0x030313D8` 回收旧列表，再 `0x03020A27→0x0302093C` 从上下文 `+0x440/+0x150/+0x58` 的回收链取节点构造；初始化、成员 `0x030E54EC→0x030CC4AC→vtable+0x00=0x030CC50C` 写 member+0x300、`0x030D7130` 处理后才 `0x03020A75` 发布 Root+0x32F8。虚表+0x10 销毁链 `0x030CB250→0x030C97C4→0x030C9820` 清 member+0x300 受 `C+0x440` 对象 `+0x94==0` 保护。**双读地址一致可被 pool ABA 欺骗，静态字段身份不能赋予安全异步读取/生命周期所有权。** 仅在未来有实证的 engine-owned 同步阶段/代际记录时开放快照，未满足则禁止实际 Hook/轮询；仍无 Shift 同实例。详见 [R94](N1_R94_ROOT_GROUP_MEMBER_IDENTITY_ABA_20261110.md)。


**2026-11-06 R93 条件性反证 / 方向收敛：** `0x02DC7E30` 精确 A/B selector 读取 +0x28 DWORD，0/3/5→true；Group `0x0327ECC6` 和成员 Packet `0x03070A7B` 均调用此函数，但不证 Shift 实际激活。R78 两 Packet XYZ 写入后分别于 `0x03164482`、`0x03164681` 设置 member+0x108 bit0x02；R87 积分器 `0x031471B5/B8` 在 bit 置位时跳过正常 XYZ 增量 `0x0314720B/23/3B`。**因此 H3 中“位保持不变仍必然无条件重复写”的版本已被原生条件否定；`member vtable+0xF0→0x03164710` 的 `0x03164776` 可清位，实际跨调用竞争仍 UNKNOWN。禁止关掉积分器/强制置位。** S3 静态 gate 已找到，下一步 S1/S2 和同一次真实 Shift 身份；无补丁授权。见 [R93](N1_R93_GROUP_MODE_AND_PACKET_MOTOR_GATE_20261106.md)。


**2026-11-05 R92 DECISION — 因果分歧定位取代事件树遍历：** 旧研究 R78 A Packet 可条件性写 `member+0x88/+0x90`（`0x03164658/6A`；另有 `0x0316443D/53/6B`）；R87 的积分器单独可写 `member+0x88/+0x8C/+0x90`（`0x0314720B/23/3B`）。二者是各自有原码支持的物理写者，**未证明在实际同一次 Shift 转向中同 Tick 共同命中，更未证明竞争造成挤压**。须先验证 A/B 是否命中、是否出现目标/运动首个分歧，才能选择有界 patch。新规范及两次测试上限见 [R92](N1_R92_CAUSAL_TRIAGE_PIVOT_20261105.md)。

**R91 新增事件分发事实与止损（2026-11-01）：** P+0x1D8 vtable 0x03AB1B48 的+0x00 为 `0x02DC9564` 暂存记录回放、+0x08 为 adjustor thunk `0x01196574→0x02DAD91C`、+0x10 为 `0x02DD06F0` 新记录接收。R91 从原字节证明 subscriber->vtable+0x10 AL!=0 时即时 `+0x08`；AL=0 时向 receiver+0x30 追加 0x38字节记录；回放 `0x02DC9564` 在 AL=0 时通知并清零 +0x34。**不能推出跨Tick、帧延迟或成员运动写入。** 有界研究未取得注册后有类型的订阅者实例，`CONTACT_TO_MEMBER_MOTOR_CAUSAL_EDGE=NOT_PROVEN`，不应继续无限遍历事件系统。转入原生阵型运动阶段/世界目标。见 [R91](N1_R91_IMMEDIATE_PENDING_CONTACT_DISPATCH_20261101.md)。

**R90 新增身份边（2026-11-01）：** C 构造函数 `0x02D98420` 在 `0x02D98D8E/92` 将当前 self 指针写入相邻栈槽，`0x02D99069/70` 把描述符传给 G；`0x02D9A046/4A` 将描述符+8 的同一个 C 写入 G+8；`0x02D9A7F7/80E` 传递给 K，之后经 child+8、config+0x138 与 `0x0300C9D1 Root+0x38` writer 到 member+0x58。**决定：C 类型身份在所述构造路径为 STATIC_PROVEN_CONDITIONAL，但不能从原始构造推出所有运行期上下文未改动、同一次玩家 Shift task/route generation 或接触订阅者的运动副作用。** `CONTACT_TO_MEMBER_MOTOR = NOT_PROVEN`；禁止盲改状态/积分器。见 [R90](N1_R90_CONSTRUCTOR_CONTEXT_PROVENANCE_20261101.md)。

**R89 新增限定（2026-11-01）：** 已在当前原始 EXE 中追通一条 C→G→P *构造/发布* 路径：`0x02D99070→0x02D9A004` / `0x02D990A6 [C+0x440]=G`；`0x02D9A373→0x02DA0800` / `0x02D9A381 [G+0xF0]=P`；`0x02DA210E [P+0x1D8]=vtable(0x03AB1B48)`；`vtable+0x10→0x02DD06F0`，后者经订阅者虚调用分发接触记录。**未证明** Steering 的 `member+0x58` 在当前实例中就是该构造器建立的 C，订阅者是否修改同一成员实际运动也未证明。不得改原生积分器、安装 Hook 或将此事件分发器当作挤压根因。详见 [R89](N1_R89_TYPED_CONTACT_RECEIVER_CONSTRUCTOR_CHAIN_20261101.md)。

**2026-10-10 binding product correction:** [PRODUCT_CAUSE_CORRECTION_20261010.md](PRODUCT_CAUSE_CORRECTION_20261010.md). The native Shift MOVE problem is **intra-unit soldier model asynchronous arrival/turning and crowding**, not a proven unit-wide stop. MOVE→ATTACK pause belongs to the earlier Lua Controller regression. Older findings about native braking, queue progress or state transfer are **mechanism evidence, not causal proof** of model crowding.

This file is normative for proposed NQTR. Labels: FACT = verified in cited source/log; INFERENCE = plausible mechanism; OPEN = unproved; PROPOSED = choice not yet approved.

| ID | Status | Issue / decision | Next proof |
|---|---|---|---|
| NQ-001 | FACT | Native Bridge original player order executes before Lua observes it; Lua and Native can diverge. | trace BridgeHost::order and current Controller poll |
| NQ-002 | FACT | Lua rollback issues nonqueued MOVE, not proof that original Native queued tail survived. | actual native order snapshot after rollback |
| NQ-003 | FACT | 12:53 Shift ATTACK blocked by G11 policy and exact Native ATTACK later rolled back. | immutable log + deterministic reproduction |
| NQ-004 | FACT | 13:18 MinHook first MOVE creation fails with status9, after retry. | isolated Windows backend instrumentation |
| NQ-005 | UPDATED / HISTORICAL GAP | Exact-file 9.0.3 queue pop/head writer is now identified (see NQ-020), but no safe detour ABI or proof that queue advancement explains per-model formation crowding. | trace formation-model target and turn consumers, not raw head mutation |
| NQ-006 | OPEN | Would early Native queue advance alone retain all engine route-guidance semantics? | geometry + queue state oracle, no assumed physics |
| NQ-007 | DECIDED GOAL | Modify WH3's **original native Shift behavior in its own call path**; do not replace it with a BSC Native scheduler, Lua shadow queue or replay system. | original-code braking/completion/attack dataflow + narrow patch proof |
| NQ-008 | OPEN | Which lock/thread handles order lifetime, queue write and cancellation? | Windows thread/exception instrumentation |
| NQ-009 | OPEN | 12:10 unpaid guide obligation, H6 conditional near-pass not confirmed in WH3. | modeled geometry and dataflow analysis |
| NQ-010 | OPEN | MH_ERROR_MEMORY_ALLOC is not necessarily exhausted RAM; MinHook executable-near allocation may fail. | allocator reason trace, Windows fault injections |
| NQ-011 | PROPOSED | All old D1/T1/H1–H8 architecture papers are archived, not current implementation authority. | docs/current + reference gate |
| NQ-012 | FACT | Native 9.0.2 mapping is static candidate; native_maps/CURRENT stays 9.0.1. | map and build provenance |
| NQ-013 | SUPERSEDED INCORRECT PREMISE | Earlier N1 assumed a vanilla Shift MOVE stop. User corrected this: native defect is models arriving/turning out of sync within one unit, with mutual crowding; prior braking-centered hypothesis is not product evidence. | follow new NQ-038/039 and formation-to-model dataflow |
| NQ-014 | DECIDED GOAL | Lua may provide optional settings/diagnostics but cannot issue replacement MOVE/ATTACK, rollback or advance original native orders in the redesigned mode. | source contract + negative instrumentation test |
| NQ-015 | OPEN / N1 BLOCKER | No matching WH3 9.0.2 EXE/disassembly in accessed materials; current repository identifies issuer and optimistic order-reader but not native MOVE update/head writer/next activation. | hash-verified EXE/Ghidra xrefs and read/write dataflow; see N1_STATIC_FINDINGS.md |
| NQ-016 | SOURCE-VERIFIED NEGATIVE | Optional Smart Guard `state_transition_hook` is a filtered Pursue/TakeUpPositions path, NOT established Shift queue progression despite its name. | separately reverse native per-frame queue consumer; do not reuse Hook17 blindly |
| NQ-017 | SOURCE-VERIFIED LIMITATION | EvidenceProbe::active_order double-reads count/head/slot; it is not synchronized and does not grant queue mutation/lifetime authority. | investigate original thread ownership, atomics/locks and retirement |
| NQ-018 | PARTIALLY CLOSED / 9.0.3 EXE | User-provided 9.0.3-labelled EXE SHA `518c4f292f275142df13b96b9db704a3db7b4870b2c519df83d850596ecc822a` and one original 40-slot head/count pop primitive now have real instruction evidence. Game-version resource, other Hook addresses/ABI and braking/completion/activation remain unverified. | pursue state/steering dataflow in N1_903_ORDER_LIFECYCLE_STATIC.md |
| NQ-019 | OFFLINE TOOLING + EXECUTABLE RE | Existing PE/Ghidra scouts have synthetic tests; **separate direct LLVM/PE analysis of real user-provided EXE** established ring pop. Ghidra runtime has not been tested; no playable WH3 behavior proof. | inspect virtual completion predicate, movement state and target handoff |

| NQ-020 | EXACT FILE STATIC EVIDENCE | Original ring pop at 0x02F4FD10 increments aliased head (+0x2D04 from UnitRoot+0x288), decrements count (+0x2D00), and wraps at 40; five verified direct calls. This is a risky *mutating lifecycle primitive*, NOT a patch recommendation. | identify caller-specific MOVE completion and native braking independently |

| NQ-021 | EXACT FILE MOVE STATUS DATAFLOW | Native MOVE constructor 0x030090BC writes VTable 0x0390B4F0. Virtual +0x10 resolves to 0x030440F8, setting object+0x20 from (related_state+0x240 == 0). In state path 0x030433B0 this flag gates ring pop. Original meaning of related-state+0x240, MOVE terminal brake, and next activation remain OPEN. | trace related-state writer, MOVE virtual +0x08, and native successor activation; see N1_903_MOVE_STATUS_CHAIN.md |

| NQ-022 | EXACT FILE TASK COUNT | `related_state+0x240` is an auxiliary native task/suborder-like collection count: append `0x02F2FFB0`, cleanup `0x02F4FD5C`, per-unit update `0x03043520`. This count feeds the MOVE completion-status byte but is NOT a geometric arrival predicate. | classify task objects and track correct lifetime; see N1_903_SUBTASK_AND_HANDOFF.md |
| NQ-023 | EXACT FILE CONDITIONAL HANDOFF | `0x0304433C` can call current order vfunc +0x40, next order +0x38 and +0x48, followed by original pop/collection cleanup. For MOVE vtable +0x40 the special state object is returned only under narrow native conditions; this is NOT universal queued MOVE lookahead. | understand MOVE+0xA0 object and native braking/activation before local patch decision |

| NQ-024 | STATIC VERIFIED SPECIAL-TRANSFER BOUNDARY | Exact 9.0.3 MOVE vtable +0x38 returns true; ATTACK vtable +0x38 returns false and ATTACK +0x48 is a noop. Native queue special handoff 0x0304433C therefore admits a MOVE successor but vetoes an ATTACK successor on this specific path. No proof of default MOVE→ATTACK failure or general MOVE continuity. | Trace ordinary ATTACK activation separately; see N1_903_MOVE_VS_ATTACK_TRANSFER.md |
| NQ-025 | STATIC VERIFIED STATE REUSE, PHYSICS UNKNOWN | MOVE +0x48 at 0x03040864 receives the existing transfer object, sets state+0x20=1, copies task payload and binds it to successor MOVE+0xA0. Current MOVE+0x40 only exposes the pointer under strict checks incl state==4. | Identify lifecycle/movement meaning of states 1/4 and terminal braking; do not bypass eligibility or refcount. |

| NQ-026 | EXACT-FILE MOVE STATE ORIGIN | The native MOVE+0x08 task work path saves address of MOVE+0xA0 into init+0x50. Task constructor copies it to task+0x80; conditional initializer 0x02F41644 obtains a state object via 0x0310ED2C and writes it through task+0x80 back to MOVE+0xA0. | Verify task creation branches, full pointer/refcount ownership, and movement meaning; see N1_903_MOVE_STATE_ORIGIN.md |
| NQ-027 | EXACT-FILE NATIVE TRANSFER REUSE LIMIT | Native state controller has a path writing state+0x20=4; successor adoption writes state+0x20=1. MOVE+0x08 may detach an existing transfer object on byte-flag, validator or scalar consistency check using engine constants 0.0 / approximately 0.01, decrementing refcount. | Classify state enumeration and actual scalar; no forced transfer or distance tuning. |

| NQ-028 | EXACT-FILE NORMAL ATTACK ROUTE | Generic original head processor 0x030433B0 dispatches active order virtual +0x08/+0x10 via 0x03043424. Issuer-derived ATTACK vtable +0x08 is 0x03025788, which submits original auxiliary attack tasks via 0x02F2FFB0. Rejection of the separate MOVE transfer gate does NOT prevent regular native ATTACK activation. | Identify MOVE predecessor's completion timing, ATTACK target validity and normal RMB contrast; see N1_903_ORDINARY_ATTACK_DISPATCH.md |

| NQ-029 | EXACT 9.0.3 STATE-MACHINE REBASE | Driver 0x0311DE74 switches over state+0x20 values 0–4. MOVE receiver 0x03040864 sets state=1 and pending payload+0x120..0x140; state-1 driver later copies to+0x60..0xA8. No physical motor semantics proven. | trace state-1 post-rebase speed/path calls; see N1_903_STATE_MACHINE_REBASE.md |
| NQ-030 | HANDOFF FLAG SAFETY CONTRADICTION | One native branch writing state+0x20=4 at 0x0311E4B5 simultaneously clears byte state+0x24 at 0x0311E4B9. Current MOVE transfer provider 0x03039FB0 requires state=4 and state+0x24!=0. Thus state4 alone cannot justify forced handoff. | find proven writer of state+0x24=1 with valid state4 and lifetime; no flag patch. |
| NQ-031 | SHARED SCALAR REFERENCE FRAME, UNPROVEN PHYSICS | Both outgoing current MOVE 0x03025DD2 and successor MOVE 0x030408AF call scalar getter 0x0301C1B4, selected by MOVE+0x9A bit4. Receiver builds state+0x140 values, stage1 copies them to state+0xA0 before outgoing reuse validates consistency. Scalar units unknown. | correlate actual original motor/path consumer, not thresholds. |

| NQ-032 | EXACT-EXE FLAG WRITER FOUND | Original state callback `0x0311E80C` writes state+0x24 at `0x0311EB10`, determined by result of complex native `0x0310F560` and another gate on `[rbx+0x4E4]`. Accepted route sets state 2; other exits set state 4. Thus state4+flag1 reachability still needs proof; see N1_903_TRANSFER_FLAG_WRITER.md. | trace validator/predicate and later state4+flag1 lifecycle; do not force flag. |\n\n| NQ-033 | INSTRUCTION-VERIFIED ROUTE PROCESSOR | 9.0.3 `0x0310F560` updates path/working fields and dispatches `0x030EA7D0` / `0x030EA6F4`; latter path reaches `0x030E88C8` with spatial distance arithmetic and derived-route writes. It is not a pure Boolean to force true. | Trace path output to actual motor/braking; see N1_903_ROUTE_GATE_ANALYSIS.md |
| NQ-034 | CONDITIONAL FLAG TRUTH TABLE | In callback `0x0311E80C` with DIL initially zero, original `state+0x24` writer yields 1 only if `0x0310F560` returns AL nonzero AND native `[rbx+0x4E4]>=2`. Meaning of mode, AL and eventual state4+flag1 reachability unverified. | Recover mode usage and state2->state4, no forcing flags or Hook. |

| NQ-035 | ORIGINAL STATE4 TRANSITIONS DIFFER | Separate state2->helper path at 0x0311E56E calls 0x0311EC28, which sets state4 at 0x0311ED63 without adjacent flag clear; a different state4 writer 0x0311E4B5 does clear +0x24. Native helper side effects/true Shift reachability not yet proven. | compare state4+flag1 lifecycle to motor updates; see N1_903_STATE4_GEOMETRY_BRANCH.md |
| NQ-036 | GEOMETRY EARLY RETURN, NOT YET BRAKING | State4 processor 0x0311F534 uses geometric sqrt at 0x0311F7D1 and threshold comparator 0x0311F8BB–C5, clears inner+0x6C and jumps to epilogue when gated. No verified desired-speed/velocity write here. | follow early-exit vs continued motor dataflow before any Hook. |

| NQ-037 | BRANCH DIFFERENTIAL VERIFIED, BRAKING STILL OPEN | 9.0.3 state-4 geometric early exit at `0x0311F8CB` jumps straight to cleanup, skipping guarded route helpers, nested `+0x40` pointer assignment and nested `+0x6C=1`. No downstream motor-speed writer or physical stop causality established. | Trace `0x0312D088` route object to native locomotion consumer, compare queued MOVE and ordinary RMB; see N1_903_STATE4_ROUTE_SETUP_DIFF.md. |

| NQ-038 | USER-CONFIRMED PRODUCT DEFECT | Original queued Shift MOVE makes soldier models inside one unit card turn/reach route points asynchronously; their orientations diverge and they squeeze/crowd each other. Actual native responsible function remains UNKNOWN. | rederive 9.0.3 formation slot assignment, per-soldier arrival/turning, and group coordination from UnitRoot; see PRODUCT_CAUSE_CORRECTION_20261010.md |
| NQ-039 | PRODUCT REGRESSION / OLD LUA | The noticeable MOVE→ATTACK stop was caused by BSC Lua active arbitration/reissue/rollback, not proven native vanilla behavior. H8 logs support overwrite of accepted native ATTACK. | disable old Lua active issuer in future Native mode; test original ATTACK without BSC competition before considering native attack patch |
| NQ-040 | ACTIVE N1 ROOT-CAUSE GAP | Existing ring pop, transfer states and route geometry evidence does not identify the source of model-level crowded turns. Blind geometry/desired-speed patch would optimize the wrong symptom. | locate formation-to-model target producer, individual soldier steering/arrival and collision consumers; prove first divergence and feasibility |

| NQ-041 | EXACT BINARY FORMATION-LEVEL ENTRY LEAD | Original unit update `0x03043648` calls `0x030421A4` (loops root+0x184/+0x188 position-bearing members, reads member+0x88/+0x90) and `0x0302AE0C` (uses root+0x32F8 and root+0x3C38) before queue stage `0x0304433C` on observed path. These objects are not yet proven individual soldiers nor per-model waypoint targets. | Trace array producers, member object types, group target writers and individual steer/turn consumers; see N1_903_FORMATION_ENTRY_CALLGRAPH.md. |

| NQ-042 | DISTINCT MEMBER LAYERS VERIFIED | On same UnitRoot, native function around `0x0303D6AD` reads separate container A `+0x184/+0x188` and B `+0x114/+0x118`; B has separate element virtual calls. A member vfunc `+0x58` can expose further child array `+0xBE4/+0xBE8`. Cannot label A positional aggregation as actual per-soldier waypoint logic or classify B with abandoned assumptions. | resolve actual member VTable/RTTI/constructor, nested child type and native target/facing writer; see N1_903_MEMBER_LAYER_TYPE_GAP.md |

| NQ-043 | POSITIVE ORIGINAL MOVE→UNIT ROUTE DATAFLOW | On exact WH3 user EXE, native MOVE worker `0x03025D70` calls route configurator `0x0301287C` at both `0x03025E91` and `0x03026022`; the latter writes original route pointer to `root+0x270` on heap/inline branches. Native adjacent member route function `0x03012A6C` invokes selected member-related vfunc `+0xC8` at `0x03012C1E`, but per-soldier identity and causality not proven. | Identify real slot/model target/facing writer and trace queued Shift to member consumer; see N1_903_MOVE_TO_UNIT_ROUTE_DIRECT.md |
| NQ-044 | UNLINKED MEMBER TASK CANNOT JUSTIFY PATCH | `0x0304725C` reads native `root+0x270` and loops root member array with pseudo-random coordinates and virtual calls; no direct E8 caller found, task may be unrelated AI/scatter. Do not claim this is chained Shift fan-out. | recover task object identity and caller or rule out as non-Shift branch. |

| NQ-045 | USER-CLARIFIED P0 ARRIVAL/PROMOTION HYPOTHESIS | Soldier crowding does not require different Shift commands: one shared unit MOVE can have independent per-model arrival tests, causing early models to turn toward leg k+1 while lagging models continue leg k. Alternative: common group leg, unequal slot/steering timing. Both remain OPEN; see N1_903_SHARED_ORDER_GROUP_ARRIVAL_HYPOTHESIS.md. | Find exact individual arrival/phase field and native group-level transition writer; discriminate hypotheses, no 'all models exactly arrived' barrier and no premature first-outlier triggering. |

| NQ-046 | VERIFIED NATIVE ROUTE-TO-BULK-MEMBER CLEAR | Original task callback `0x0301C0B0` reads shared `root+0x270` and directly calls `0x0302BC30`; native task may update route via `0x0301287C`, then loops root A-member vector +0x184/+0x188 and clears bit0 at each member +0x6C/+0x70. This proves per-member bulk status control under a shared route context, NOT member-specific waypoint arrival. | Resolve callback task identity, queued MOVE reachability and member-specific next-leg/facing writer; see N1_903_MEMBER_STATUS_AND_SPATIAL_CONSUMER.md. |
| NQ-047 | VERIFIED SEPARATE MEMBER SPATIAL SUBSYSTEM | Original `0x03057B68` filters group children by `member+0x6C & 2`, calculates `sqrt(dx²+dz²)+member+0xA0`, returns max; `0x03058E0C` and `0x03086910/0x030880E4` use it in pairwise geometry checks. Cannot call this Shift waypoint progression; no proven call from ordinary queued MOVE. | Establish exact movement consumer/collision function or rule out as unrelated AI/encounter geometry. Do not patch distance thresholds. |

| NQ-048 | VERIFIED DIRECT MOVE→NATIVE GROUP-MEMBER FANOUT | Exact 9.0.3-original MOVE issuer `0x030323C8` E8 `0x03032965` → `0x0302DB44`; this builds group `0x0301B8E4` from root A-member list, configures shared route `0x0301287C`, then calls `0x030D5490`, which issues index-specific payloads to each group element via vfunc +0x368 (site `0x030D550F`). Member concrete type, virtual method and independent arrival logic remain unproven; see N1_903_NATIVE_MOVE_MEMBER_FANOUT.md. | Resolve concrete virtual +0x368 implementation and native member task completion/target/facing writer; compare shared vs per-member leg phases before proposing any Hook. |
| NQ-049 | FALSE QUEUE-COUNT ARRIVAL HINT | Auxiliary function 0x03022A4C reads root+0x2F88 only when input DL==0; currently located only direct caller 0x03043289 passes DL=1, bypassing the count check. No evidence for waypoint-arrival decision in this count. | Do not treat global count/read or secondary branch as a shared soldier arrival predicate. |

| NQ-050 | REAL ORIGINAL MEMBER COMMAND RECEIVER RESOLVED | Exact EXE VTable+0x3F8 getter `0x008F37B0` returns member+0x300 (matches native group-add cleanup). 38 constructed vtables use it and have real RIP-relative constructor references: 36 map member+0x368 to `0x0306B9F0`, one delegates via `0x0306B9CC`, one specializes `0x03117CE0`. Common receiver routes to per-member +0x100/+0xE8 methods. See N1_903_MEMBER_VIRTUAL_RECEIVER_RESOLVED.md. | Follow downstream original per-model completion/next-leg writer; no unverified Hook. |
| NQ-051 | PER-MEMBER COORDINATE AND ROUTE CACHE WRITERS FOUND | Member method +0x100 `0x03073568` calls `0x0315F4E0`, which writes member+0x88/+0x90 coordinate-like values, +0xB0 angle-like value, +0x108/+0x155 flags. Shared postaction `0x03056ED4` writes member+0x910 cache and member+0x930 native route pointer via `0x0312D088`. None yet proves a model-specific waypoint phase/arrival Boolean. | Identify actual target/pose meaning and per-model arrival/transition decision with crossreferences, avoid treating coordinate writes as arrival. |

| NQ-052 | STRATEGY +0x20 IS FORMATION LAYOUT, NOT WAYPOINT COMPLETION | Exact original game eight strategy vtables: +0x20 methods compute layout-sized integer from group member count (sqrt(n), min(13,n), lookup(n)+1, spacing dependent values). Native `0x0302BC30` caches integer at task+0xB8; this cannot be treated as group arrival/route phase. The *group object's* different virtual +0x20 at `0x030D5522` resolves through group VTable `0x0390F5F0` to `0x030E0AA8`. | Exclude both guessed strategy+0x20 and task+0xB8 from waypoint-promotion Hook sites; see N1_903_LAYOUT_COUNT_NOT_ARRIVAL_DISCONFIRMATION.md. |
| NQ-053 | SHARED TARGET BROADCAST + PER-MEMBER ACTION BRANCH | Original native fanout invokes strategy+0x48 ONCE, then member+0x368 for each indexed target; receiver `0x0306B9F0` branches on member+0x104, invoking +0x100 or +0xE8 and independent local cache code. Member+0x104 semantics, actual leg switch and physical crowding causality remain UNPROVEN. | Need producer of typed member+0x104 and downstream real arrival/heading consumer, not merely same numeric offset in unrelated types. |

| NQ-054 | POSITIVE PROOF OF DIFFERENT MEMBER HEADING ASSIGNMENTS | Native strategy+0x48 `0x030CA218` (real constructor-backed VTable `0x0390F180`) generates per-member position and 16-bit heading records; `0x030D5490` distributes each record+0x22 via native payload+0x40, member `0x0306B9F0` receives it, and both action paths can write member+0xB0. Original 3×3 two-corner branches give distinct codes 0xE000 and 0x6000 under same base direction. Actual motion velocity and whether ordinary Shift selects that strategy remain OPEN. | Verify ordinary Shift strategy selection and downstream actual member velocity/turn updates; do not force common heading; see N1_903_PER_MEMBER_DIFFERENT_HEADING_PROOF.md. |

| NQ-055 | POSITIVE ORIGINAL MEMBER→SLOT PAIRING, CONDITIONAL COLLISION | Exact original MOVE `0x0302DB44` -> source-ordered group construction -> `0x030D5490` uses `group_member[i]` with `record[i]`. This specific fanout has no nearest-old-position matching. Mode3 3×3 fixed-identity +180° straight interpolation produces midpoint pile-up, but real Shift mode/interpolation/avoidance unproven. | See N1_903_SLOT_IDENTITY_POSITIVE_AND_NEGATIVE.md; verify actual queued-turn mode and source identity stability before any mapping Hook. |
| NQ-056 | VERIFIED COUNTEREXAMPLES TO PERMANENT GROUP INDEX | Native `0x030E0460` detaches a member from its old group. Old group VTable+0x08 `0x030DD3F4` uses strategy+0x60: mode3 false -> swap-last (`0x030DD469`) on member removal; other strategies true -> +0x70 replacement lookup. The original new group is rebuilt from root member source list, so old-group reordering alone does not prove new-group remapping on a casualty-free turn. | Distinguish old-group reindex after loss vs normal new group source order; preserve member identity, no speculative slot mutation. |
| NQ-057 | POST-FANOUT GROUP CORRECTION EXISTS | Group VTable+0x20 at `0x030D5522` resolves to `0x030E0AA8`; native geometry/status methods `0x030CCBDC` and `0x030E07C0` can run, including record-status changes. It refutes claim that engine has no post-target group processing, but no proven safe collision avoidance or remapping yet. | Trace any original issued-target edit/velocity response; don't claim unavoidable model crossings. |

| NQ-058 | CORRECTED GROUP REMOVE VERSUS FORMATION SLOT REMAPPING | Old-group removal `0x030DD3F4` swap-last can be triggered during original MOVE group rebuild via `0x030E0460`; it is generic removal/compaction, not proof that normally turning soldiers receive optimized reassigned slots. New group rebuilt from root member order. | Do not cite old-group swap-last as normal corner anti-collision; see N1_903_MODE_AND_DIRECTIONAL_AVOIDANCE_CROSSCHECK.md. |
| NQ-059 | DYNAMIC MODE AND MIXED STRATEGY PROOF | Original MOVE reads `[[UnitRoot+0x3D48]+0x248]`; a native configuration setter can write varying mode IDs. Mode3 grid and mode5 template transform/append have no demonstrated global shortest-member-movement assignment in bounded issuance path. Mode0 invokes additional strategy subobject virtuals; blanket CA-omission claim not supported. | Runtime specific unit mode and downstream physical steering must be independently shown. |
| NQ-060 | NATIVE MOTION-DIRECTION SENSITIVE GEOMETRY EXISTS ELSEWHERE | `0x03086910` checks sign of 2D dot(relative member positions, member XYZ displacement rate), can call pairwise `0x03058E0C`; upstream original E8 chain `0x030827E0→0x030880E4→0x03086910`. Original Shift MOVE reachability/actual collision avoidance still unproved. | Trace native collision/steering consumer of actual per-member targets before selecting patch. |

| NQ-061 | WH3 OBSERVED PROGRESSIVE SHIFT CROWDING — DEFECT CONFIRMED | Real V3 native Shift movement of UnitRoot 0x2128a6f80 around t35–43s progressively rotates observed centroid travel direction ~179° while in 29/40 200ms member-sample frames the nearest pair is <1.0 units (min 0.474). Ordinary MOVE 0/139 vs queued 85/194 frames <1.0 in this recording. CA's progressive bending is desired; this establishes reported crowding without normal/Shift geometry matching. | Use actual executed MOVE/member trajectory chain to choose patch predicate, then test same Shift turn before/after; see N1_903_PROGRESSIVE_SHIFT_TURN_REAL_BASELINE.md. |
| NQ-062 | PATCH CAUSALITY SEPARATE FROM DEFECT EXISTS | During logged t35–43s turn, same-unit MOVE-work entrances occurred at t34.154,34.194,34.239s and next t47.460s; no fresh top-level MOVE-work entrance was recorded during the compressed turn interval. V3 did not hit separate 0x0302DB44→0x030D5490 fanout; do not patch mode3 code based on this actual mode0 game motion. | Trace active 0x03025D70→0x0301287C→0x02F2C734 to group model trajectories and any unsafe slot/phase change; no proof-moving goalposts. |

## Safety constraints
- Never revive retracted Entity+0x18 MovementComponent claim. Do not bind quarantined physical APIs into command completion.
- No guessed new Hook location, signature, VTable, native queue write offset or mutation without independent evidence.
- No unbounded retry of MinHook after uncertain partial apply; process-restart-required remains a legitimate fail-closed state.
- Existing high-level behavior acceptance remains exactly the user product contract in PRODUCT_CONTRACT.md.
- Questions that require WH3 runtime remain marked OPEN and are not hidden inside synthetic test success.

## Decision record
- 2026-10-10 / D-NQ-018 (user technical clarification): independent *arrival decisions* within one unit may explain divergent headings under one common queued Shift command. Prioritize proof of model-level leg promotion versus group target update; reject unsupported premise of different high-level commands and naïve wait-for-all synchronization.

- 2026-10-10 / D-NQ-017 (user correction, highest precedence): explicitly separate **vanilla intra-unit soldier crowding on chained Shift MOVE** from **BSC Lua Controller MOVE→ATTACK stopping regression**. Stop prioritizing terminal braking, early queue-head advancement or geometry threshold tuning until connected to actual model-level divergence. Preserve earlier exact-file N1 research as engine mechanism evidence only. No runtime patch authorized.

- 2026-10-09 / D-NQ-001: freeze H8 as a reference candidate only; start documentation-only NQTR on independent branch.
- 2026-10-09 / D-NQ-002: prioritize finding real Native queue completion/advance authority over more Lua threshold patches.
- 2026-10-09 / D-NQ-003: preserve old design/experiments byte-identically in docs/past_doc, make current directory only active documentation.
- 2026-10-09 / D-NQ-004: Retain native mapping as evidence only; never write the game queue based on guessed fields.
- 2026-10-09 / D-NQ-005 (user correction): **Directly patch original WH3 Shift behavior.** Reject the proposal for a BSC-specific Native transition decision owner or an alternative order scheduler. Research original model-level formation target, waypoint progression and coordination; old Lua ATTACK regression is a separate track.

- 2026-10-09 / D-NQ-006: N1 first static source/map triage recorded; no new RVA/ABI promoted, no original shift patch authorized.
- 2026-10-09 / D-NQ-007: switch current executable target to WH3 9.0.3; preserve all 9.0.2 source/maps as historical evidence, do not treat previous RVAs as runtime-compatible with 9.0.3.
- 2026-10-09 / D-NQ-008: N1 tooling is read-only, must never auto-promote bytes/offsets to confirmed Hook or patch. Offline test successes are tooling contracts only. Require actual exact-build MOVE completion/braking dataflow before N2.

- 2026-10-09 / D-NQ-009: user-provided 9.0.3-labelled EXE statically analyzed; native ring pop and callers identified. No runtime Hook, ABI or gameplay claim promoted; see N1_903_ORDER_LIFECYCLE_STATIC.md.

- 2026-10-09 / D-NQ-010: exact-file MOVE constructor/virtual status dataflow identified; cannot equate status zero-check with physical arrival or authorize head manipulation.

- 2026-10-09 / D-NQ-011: native task-count and conditional successor-transfer paths documented. No forced status/queue-head mutation and no new Hook authorized.

- 2026-10-10 / D-NQ-012: exact-file static native MOVE/ATTACK special-handoff eligibility differs; do not force ATTACK eligibility or assume the branch is universal Shift progression. No patch authorized.

- 2026-10-10 / D-NQ-013: exact-file state-object writeback and native conditional invalidation documented. No fabricated eligibility patch, counter edits or forced transfer authorized.

- 2026-10-10 / D-NQ-014: ordinary ATTACK head activation confirmed distinct from native MOVE transfer. No `ATTACK+0x38` forcing; no substitute ATTACK issue.

- 2026-10-10 / D-NQ-015: original `state+0x24` writer and validator call now located. Native flag cannot be treated as fixed boolean permission or tuning constant; no Hook approved.\n\n- 2026-10-10 / D-NQ-016: reject patching the stateful route processor to always accept or bypassing mode/flag checks; exact-file evidence documents side effects and per-path mode requirement.

Do not call any proposal 'implemented' until committed code and the corresponding tests exist.


## 2026-10-10 — N1 code experiment: queued continuation without native state inheritance

**Experimental source:** `src/native_bridge/experiments/fresh_continuation/`. Original exact EXE `518c4f292f275142df13b96b9db704a3db7b4870b2c519df83d850596ecc822a`. At `0x0304459D`, original byte span `ff4618498d4e18498b4618488bd6ff5048` increments shared-state reference and calls successor MOVE+0x48 transfer; `0x030445AE` continues with original pop. The opt-in 5-byte patch `e90c000000` skips **both** reference increment and transfer, preserving original queue processing. RMB MOVE constructor starts with `MOVE+0xA0=null` (`0x030090E7`), so next queued MOVE begins via fresh original path. This is a proof of a **native behavior change**, not of decreased member compression.

**Risk/decision:** Do NOT automatically enable or ship this as the BSC fix. Native inheritance may be essential to CA's gradual bends, and skipping it could recreate stop-and-start movement. Exact SHA guard, reversible bytes and private-process DLL build cannot establish WH3 game behavior. OFFLINE exact EXE, real x64 synthetic byte execution and Windows private-process refusal tests are different grades. Pending firm geometry/route continuity acceptance; the user requests **zero additional game tests** until a causally grounded fix plan exists. If offline/engine evidence disconfirms preserving gradual turns, reject this prototype and continue Mode0 original segment-target continuity instead of retuning or reopening Lua controller.


## 2026-10-24 — R74 Group roster mutation / B2 sender race boundary

Original EXE static positive: Group rebuild 0x030209EC transfers each member via 0x030E54EC, which can remove the member from its *old* Group before the new Group is published. R73 B2 sender rereads array and count from a retained Group pointer. This is a possible conditional alias hazard, NOT evidence that two native jobs run concurrently or that ordinary Shift crowding was caused by it. Decision: no Group lock/vector mutation patch; R75 bounded overlap/serialization audit or deprioritize this hypothesis. Full report: N1_R74_GROUP_ROSTER_WRITER_PROVENANCE_20261024.md.


## 2026-10-26 R75 — Group roster race de-prioritization

Exact current game EXE bounded E8/UNWIND/objdump census finds 4 callers of builder 0x030209EC, 4 callers of shared sender 0x0326A994 (only two typed to B2), and 9 callers of related entry 0x03032C48. R74 old-group roster writes and R73 repeated reads remain real, but no verified same-instance same-generation actual overlapping execution, task thread assignment or missing outer serialization exists. **Decision: ROSTER_RACE_CAUSAL_LINK = BLOCKED/DEPRIORITIZED, NOT IMPOSSIBLE**. Do not patch Group+0x24/+0x28 or invent locks. Reopen only with genuine scheduling/identity evidence. See N1_R75_ROSTER_RACE_SCHEDULER_DECISION_20261026.md.


## 2026-10-26 R76 — Goal/motion branch discriminator

On current original EXE, Steering 0x03059BC8 can bypass world-goal resolution behind a candidate/velocity-dependent gate; when it does resolve, 0x03121F54 and 0x02F3D668 write temporary caller stack output, NOT direct persistent member+0x1E0. Typed member's independent +0x20 dispatch reaches actual XYZ integrator under flags. These are original code facts, **not** proof of the player's Shift crowding root cause. Decision: do not NOP goal branch or force flags; R77 bounded search for verified post-Steering to delta provenance. No live Hook.


## 2026-10-27 — R77: do not equate fixed slot indices with intrinsic crowding

User-corrected product definition: **squeezing/crowding is an emergent multi-member spatial condition, not an engine action/state/Hook name.** Current exact EXE has conditional Group A fanout `0x030DA51C` pairing member[i] with 48-byte record[i] after strategy virtual+0x48. Synthetic controls decisively refute 'fixed indices must crowd': continuous rigid turning preserves 3.0 spacing while 180° straight interpolation reaches zero; phased 90+90 retains >0 spacing; staggered member phase changes spacing. These are not WH3 measured trajectories. Therefore no automatic record reassignment, fixed speed tweak, global collision flags or Hungarian patch. R78 only trace actual strategy/path to final world goal; avoid extending unrelated call trees.


## 2026-10-27 R78 — A record is not proven navigation waypoint

Current SHA exact-EXE static dataflow: A fanout fifth argument 1 activates member-specific Packet modifier; Packet bit0x50=0x26; +0x51 bit0x02 is first cleared, then re-set by 0x02F775AC. Member receiver transforms reference-aware position and reaches member virtual+0x100 or +0xE8 with **physical XYZ stores +0x88/+0x90**. Do not treat A record[i] as persistent member navigation goal +0x1E0/+0x1F0. Reject unproven indexed goal remap/Hungarian/velocity patch. Queued Shift A/B identity and actual crowding causality UNKNOWN. R79 bounded audit genuine goal setter 0x0311E5DC. R78 report linked in README.


## 2026-10-27 R79 — Nav-goal setter control-flow proof, no premature patch

Exact current EXE proves 8 E8 callers across 7 PE functions of navigation setter 0x0311E5DC. Member-local 0x03076F64 has conditional pre-staged member+0x838 goal submission and conditional new staged record creation via 0x0311F34C followed by further submission. Setter normally copies member+0x1E0/+0x1F0 even when same-frame xyz differences are below 0.01f; epsilon only participates in conditional clearing of member+0x1B0/+0x24C. Additional state/bit15 branches may bypass copy. This is NOT a queued Shift task attribution or abnormal movement proof. Decision: don't modify epsilon/state flags or force same goal across all models. R80 bounded owner/route provenance of builder 0x0311F34C.


## 2026-10-27 R80 — Member-local route selector, not a Shift waypoint number

Typed same-member local controller +0x718 and input+0x910 feed candidate builder 0x0311F34C. It calls 0x03132178 with three conditional candidate sources: selector-value-3 manager special field, input reference+0x80, fallback query. It checks returned handle against a member-local linked list and may advance its cursor. **Do not equate selector value 3 to formation Mode3, or cursor to queued Shift leg; no same-UnitRoot generation proof exists.** Current decision: no forced cursor sync, mode flags, target remap or Hook. R81 bound to ownership/writer proof; root cause still unknown. R80 report is indexed in README.


## 2026-10-27 R81 — member controller constructor context is not automatically UnitRoot MOVE identity

Exact original EXE constructor 0x03052BA8 sets `member+0x718/+0x720` to the value read from **same member+0x58**, and initializes `member+0x738`, `member+0x740`, and input reference `member+0x920` to NULL. Candidate resolver consumes `&member+0x910`, may read that reference and member-local controller option. Other functions 0x03054AD0 and 0x03086170 WRITE the same numeric +0x910 offset on a separate context-manager object, not the ordinary member. **Decision:** reject same-offset cross-type caller inference; no proof of live member reference writer or UnitRoot+0x38 pointer/task-generation equality. No forced cursor/flag fix. R82 strictly type-bind base member context to UnitRoot or mark alias UNKNOWN.


## 2026-10-27 R82 — typed constructor Root context equality, not Shift epoch identity

Exact EXE Root/member construction 0x03012F44 -> 0x03052BA8 -> 0x030F31D8 -> 0x031417F4 copies `[Root+0x38]` into member+0x58 and local controller +0x718/+0x720. Independent Root Group construction 0x030209EC -> 0x0302093C -> 0x030C7CB8 -> 0x030C7DBC copies `[Root+0x38]` into Group+0x10 and retains Group+0xA10=Root. This proves **shared typed source field** on specified call paths; NOT equal values across construction times, all member types, or one queued Shift task generation. Do not force cursor, roots or contexts to synchronize; R83 only audit explicit Root+0x38 writers / member context retention. Root-cause and safe patch still unknown.


## 2026-10-27 R83 — bounded Root-context and member-controller rebind hypothesis STOP

Typed PE object tracing demonstrates that 0x0300B178 keeps the Root-like object in RBX from incoming RDX, while RCX/RDI denote a separate auxiliary object. Its write 0x0300B23A [RCX+0x38] and BYTE store 0x0300BAD6 [RDI+0x720] are NOT Root-context and ordinary-member controller QWORD rebinds. In bounded, fully disassembled Root/MOVE/Group and ordinary member ctor/goal-worker functions, no correctly typed *direct* runtime rebind was established. This does NOT prove global constness, lack of alias writes, or same Shift route epoch. Context pointer is not a verified waypoint generation. Decision: STOP repeated offset-only writer discovery, do not patch Root context/member+0x720. R84 only a typed member+0x738 candidate-source assignment. See N1_R83_ROOT_MEMBER_CONTEXT_CONTINUITY_STOP_20261027.md.


## 2026-10-27 R84 — bounded member+0x738 candidate-reference writer STOP

On matching original game EXE, ordinary member vtable+0x4A0 points to 0x030751E4, whose same-member `member+0x738` QWORD read conditionally calls 0x03126964 on the referent; that callee checks/modifies the referent's own flags and associated objects, NOT the member pointer. Typed target builder 0x0311F34C reads inline controller+0x20 seven times, with no direct writes in the full bounded function. Apparent +0x738 DWORD writes at 0x0300BB6A and 0x0303A16A concern different object types and are not member pointer setters. **No actual member runtime setter or queued Shift epoch link proven**; no forced pointer/cursor edit, no Hook, no gameplay patch. R85 one typed setter/owner lead only, otherwise return to spatial crowding diagnostics.


## 2026-10-27 R85 — stop typed +0x738 false setter chase

Exact WH3 original code identifies a real indirect writer to a **different type's** +0x738 vector header: 0x02FA66F8 passes &other_object+0x738 to 0x02F93ABC, a 24-byte-record vector append (capacity,count,buffer). Ordinary member+0x738 is typed only as constructor-null and later read, including member virtual +0x4A0. No proven runtime setter with ordinary member object identity; offset-only analogues, stack locals and DWORD writes must not be promoted. **R80-R85 pointer-writer hypothesis DEPRIORITIZED, not globally disproven.** Preserve vanilla Shift, RMB and attack; no Hook or patch. R86 pivot to actual multi-member goal/phase/distance geometry.


## 2026-10-30 R86 — crowding is a simultaneous spatial relation, not an action code or path-segment intersection

R86 proves a **mathematical counterexample**: spatial centerline crossings whose actors arrive at different times can have minimum SAME-TIME distance 2.0, while parallel nonintersecting paths can remain 0.7 units apart continuously. On a 3x3 grid fixed indexed targets with ideal smooth rigid rotation preserve about 3.0 spacing, single straight 180 interpolation collapses to zero, and synthetic per-member ±0.18 phase lag can reduce spacing to 1.47. **All are synthetic dimensionless distances and not WH3 collision radii.** The current original EXE only types the real member physical XYZ+0x88/+0x8C/+0x90, the local goal+0x1E0 and reference+0x1F0, world-frame converter 0x03121F54, and branch-controlled Steering/integrator. It does not give one same-Shift-epoch multi-member trace. Prohibit assigning cause based on crossed static goals, identical stored local XYZ, or model threshold; preserve original native Shift/RMB/attack/avoidance and do not deploy guessed Hook/velocity/slot patches. R85 pointer offset hunt closed.


## 2026-10-30 R87 — Steering contact callback not proven physical motor writer

Static original EXE 0x03059BC8 selects a neighboring candidate with position, velocity, +0x74 priority and +0x80 associated pointer comparisons. Its 0x0305A800 E8 invokes 0x03085114, which forms a two-actor contact payload and delegates at 0x030852A7 through a +0x1D8 subobject's vtable +0x10. Bounded direct instructions do NOT directly store member+0x13C/+0x140/+0x144 pending displacement or member+0x88/+0x8C/+0x90 actual XYZ; virtual callback side effects remain UNKNOWN. In contrast, physical integrator 0x03146FF0 has confirmed own-member heading adjustment to pending X/Z at 0x03147199/A1, a separate velocity/mode pending XYZ path 0x0314745D/65/6D, and condition-controlled physical XYZ consumption 0x0314720B/23/3B. These are distinct gated paths, not an established neighbor contact → movement error chain. Steering post-handler 0x0308D830 also gated by specific state and extra tests; do not assume it executes every normal Shift frame. Do not patch shared integrator or force member goals/heading. Same UnitRoot of contact pair and queued Shift epoch are not proven.
