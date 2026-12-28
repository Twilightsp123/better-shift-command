# BSC — corrected verification and evidence gates

**2026-11-29 R100:** 46/46 exact original instruction bytes/LLVM starts, 3 constructor vtable LEA targets, 4 relative calls; 29/29 local synthetic tests. Actual Windows PSS smoke and full owned-child extractor test remain separate gates, not gameplay validation. [R100](N1_R100_PSS_CLONE_DIAGNOSTIC_PROTOTYPE_20261129.md).

**2026-11-29 R99：** 直接以用户真实原 EXE SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496` 执行本地审计：20个受限LLVM范围（15 unwind、5叶），110/110 原始字节/指令起点，24/24 E8、6/6 vtable、5/5 Root update直接E8 调用。完整本地20/20测试通过（含真实EXE及篡改call目标拒绝）；无EXE 18 PASS/2 SKIP。公共仓库同步18项离线逻辑控制及源判别器；完整私有验证器、ASM与manifest在R99 ZIP。**R98历史ZIP backing bytes取回失败，未嵌套；没有实际游戏采样或补丁，不证明根因或CI状态。** [R99](N1_R99_SLOT_SERIAL_NATIVE_QUEUE_TRANSITION_20261129.md)。


**2026-11-20 R98 匹配原 EXE 的有类型调度静态验证：** SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496`，AMD64/ImageBase `0x140000000`。15 个受限函数/代码范围 **326/326 完整原始字节与 LLVM 真实起点；9/9 E8、5/5具体 shortTask vtable 指针、27/27原生语义锚点、12个有 PE unwind 的不同函数范围**。真实 EXE **32/32 unittest**，公共模式 **28 PASS/4 SKIP**。负对照包含同一 arena 不同 route、同一 Group 地址不同 incarnation、错误 EXE 和篡改 manifest fail-closed。**只证原生静态调用，未证实际 Shift 时序、工作线程、寿命锁、群体挤压根因，也未进行 gameplay 修复测试**。 [R98 报告](N1_R98_TYPED_SHORTTASK_ARENA_DISPATCH_20261120.md) · [公共契约测试](../../tests/test_n1_r98_root_arena_scheduler_contract.py)。


**2026-11-20 R97 原 EXE/任务所有者验收：** Win64 SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496`。在 11 个有界代码范围复核 **522/522 完整机器码+LLVM 真指令起点、16/16 E8、5/5 具体短任务虚表槽位、25/25 语义锚点**。无 unwind leaf (如 `0x02F53FDC` 和 `0x008D3C60`) 明确排除函数 unwind 计数；其余按 PE 真实 owner 范围校验。匹配原 EXE **21/21 本地 unittest PASS**，公共模式 **19 PASS/2 SKIP**。全可执行节 E8-rel32 原始编码到 callback `0x02F5B1E4` 为零，只排除直接 E8。逻辑反例（槽位别名变化、Group ABA）为合成，不是游戏实测。**无 Shift 同实例、live Hook 或 gameplay patch**。见 [R97](N1_R97_SHORTTASK_DISPATCH_GENERATION_BOUNDARY_20261120.md) 和 [公共聚焦测试](../../tests/test_n1_r97_shorttask_dispatch_contract.py)。


**2026-11-17 R96 原始 EXE 静态复核：** 精确 SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496`；九个受限原生函数区间 **131/131 完整原码、131/131 LLVM 真实指令起点、10/10 E8、1/1 E9、2/2 具体虚表入口、17/17语义锚点、9/9 PE unwind 归属核对通过**。本地 23/23 unittest（含匹配原始 EXE、错误 EXE fail-closed），公开无 EXE 21 PASS/2 SKIP。离线证据包括即刻/队列错误观测点及对象池 ABA 的停止规则，不含实机。完整 manifest /审计器/9段反汇编在本地 R96 ZIP，GitHub 同步 [公开聚焦契约](../../tests/test_n1_r96_queued_owner_contract.py) 与 [R96 报告](N1_R96_QUEUED_OWNER_SAMPLING_BOUNDARY_20261117.md)。


**2026-11-17 R95 S2 只读原 EXE 证据：** 版本 SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496`；局部离线严格审计六段包含 nav/packet 两种解析器、reference 3×3+translation、Packet 两路调用、Steering 使用和 setter：**120/120 真实机器码、120/120 LLVM 起点、5/5 E8、4/4 Jcc、18/18 语义锚点、6/6 PE unwind 归属 PASS**。本地 27/27 unittest（1 原EXE、1 错EXE拒绝），公共 25 PASS/2 SKIP；合成测试包括平移、旋转、非单位矩阵、相同 local 不同 world、不同 local 相同 world、混 epoch fail-closed。**无实机、无 gameplay patch**。本地完整清单在 R95 ZIP；GitHub [焦点原码测试](../../tests/test_n1_r95_native_source_contract.py) 和 [纯离线世界解析测试](../../tests/test_n1_r95_world_goal.py)。详见 [R95](N1_R95_S2_REFERENCE_AFFINE_WORLD_GOAL_20261117.md)。


**2026-11-10 R94 只读静态验收：** 用户原始 EXE SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496` 匹配；85/85 PE 原始机器码和 LLVM 指令起点；9/9 E8、2/2 E9、2/2 Group 虚表入口、15 个不同 unwind 函数范围、6 条无 unwind 指令；本地 15 PASS（含匹配原始 EXE），公共 14 PASS/1 SKIP。生命周期模型包含 ABA 双重自洽负对照、不合法 root/group/member 反向指针、错误 EXE、被篡改 manifest 的 fail-closed 检验。**不含 live 进程验证、实际 Shift 命中、world goal 或游戏修复；S1 静态 PASS、运行期安全 BLOCKED。** [R94](N1_R94_ROOT_GROUP_MEMBER_IDENTITY_ABA_20261110.md) · [公共合同](../../tests/test_n1_r94_group_identity_aba_contract.py)。


**2026-11-06 R93 S3 原生分支核验：** 实际原 EXE SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496` 上 64/64 完整机器码与 LLVM 起点 PASS；4/4 E8、5/5 Jcc、3/3 member vtable；6 PE unwind 函数范围 + 8 无 unwind pin；22/22 本地 unittest（2 直接 EXE）与 20 PASS/2 SKIP 公开模式。额外 256 个合成标志输入仅是逻辑门槛契约，不是 WH3 游戏进程测试。S3 字段与阶段条件来源经本地审计器验证，实际 Shift 命中/群体空间挤压根因仍未证明。见 [R93](N1_R93_GROUP_MODE_AND_PACKET_MOTOR_GATE_20261106.md) 及 [公开测试](../../tests/test_n1_r93_group_mode_physics_gate.py)。


**2026-11-01 R91 原 EXE 验证（当前 SHA `9bd58c63...`）：** 66/66 完整字节及 LLVM 指令起点，3/3 直接 E8，5/5 Jcc，1/1 adjustor thunk 跳转，接收器早/晚虚表 6/6，PE unwind 64/64 引脚归属于4个函数，2个无 unwind thunk 原码及 LLVM 通过。`0x02DD06F0` 的精确绝对指针匹配 2 处。18/18 本地 unittest（含两项原 EXE）；公共 16 PASS / 2 SKIP。**非游戏内修复验证，跨Tick 时序与 motor 因果未知。** [R91 原码报告](N1_R91_IMMEDIATE_PENDING_CONTACT_DISPATCH_20261101.md)。

**2026-11-01 R90 验证边界：** 精确匹配 EXE SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496`。本地 67/67 原始机器码与 LLVM 真指令起点、12/12 E8 RVA 目标、67/67 unwind 归属（14 个不同函数范围）、27/27 unittest（含2项真实 EXE）。公共无 EXE 环境 25 PASS/2 SKIP。公开 [R90 浓缩契约测试](../../tests/test_n1_r90_constructor_context_contract.py) 只有27个聚焦原码 pin，不可与本地67项混记。**尚无 Windows gameplay 跟踪、Hook 或修复验证。** [报告](N1_R90_CONSTRUCTOR_CONTEXT_PROVENANCE_20261101.md)。

**R89 精确原 EXE 静态验证（2026-11-01）：** 当前 SHA `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496` 上 26/26 完整 opcode + LLVM 起点、3/3 E8 目标、8/8 unwind、1/1 vtable +0x10 函数指针 PASS；14/14 本地单测（含 2 项真实 EXE）；公共离线 12 PASS /2 SKIP。**不是实机 gameplay 通过**。完整事实边界见 [R89 报告](N1_R89_TYPED_CONTACT_RECEIVER_CONSTRUCTOR_CHAIN_20261101.md)。

**First read [PRODUCT_CAUSE_CORRECTION_20261010.md](PRODUCT_CAUSE_CORRECTION_20261010.md).** The vanilla Shift MOVE issue is **asynchronous individual soldiers within a unit arriving/turning into one another**; native full-stop at intermediate waypoints is **not** an established defect. MOVE→ATTACK pausing was a legacy **Lua Controller** regression.

## Binding proof standards after real V3 capture (2026-10-10)

[N1_903_PROGRESSIVE_SHIFT_TURN_REAL_BASELINE.md](N1_903_PROGRESSIVE_SHIFT_TURN_REAL_BASELINE.md): **DEFECT EXISTS = PASS**. At 35–43 s of actual original queued MOVE on one unit, centroid motion direction progressively swept ~179°, while member spacing stayed <1.0 in 29 of 40 frames; ordinary MOVE had 0/139 such frames in this recording and Shift 85/194. This is *observed within-unit crowding during gradual CA turns*, not a demand that CA move through 180° in one step. Do not require identical normal RMB path geometry to accept the reported defect. Do not make the user re-prove it.

**PATCH SITE = OPEN:** Need x64 instruction/dataflow showing candidate original target/phase/steering policy affects actual execution. V3 active MOVE was `0x03025D70`; the independent `0x0302DB44→0x030D5490` fanout was not hit, so it is not safe to patch mode3 grid logic based on this capture. **PATCH EFFECT = OPEN:** only a later before/after test of the SAME original queued Shift bend will establish improvement; preserve the CA progressive turn path and all normal order semantics. An exact normal-right-click geometric match is NOT a prerequisite.

## Evidence tiers

- **STATIC:** exact-file disassembly, original function/dataflow, group/formation slot and per-soldier pointer provenance, ownership/ABI. Native ring pop or route-processing instructions alone do not establish model-level behavior.
- **OFFLINE:** only evidence-derived differential tests of a localized original engine predicate; synthetic model tests cannot prove actual soldier formation quality.
- **WINDOWS:** exact-hash guarded runtime patch installation, ABI, call-through, fault cleanup and disable/quit safety; never silently retry forever.
- **WH3:** one consolidated final in-game test. Required to assert that *soldier models* turn together better, avoid intra-unit crowding, or that Lua regression is absent.

## Static and offline regression matrix

1. **Formation allocation:** trace one unit MOVE command through original formation target/pivot/slot assignment to individual soldier destination and turn/arrival logic. Ensure same-card soldier identity and model lifetime.
2. **Model phase coherence:** same unit's leading vs trailing soldiers on straight, 90°,135°,180° turns, dense short zigzags; verify native branch invariants for early turn/target promotion vs mixed model phases.
3. **Blocked/late model cases:** path obstruction, variable model speed, collision/avoidance, incomplete formation, terrain and casualties; localized patch must not deadlock whole unit waiting for an absent model or ignore route bends.
4. **Formation semantics:** maintain unit facing, relative slot assignment, steering/turn ability, collision behavior and recovery, without implementing our own physics solver.
5. **Queue invariants:** original head/count, sequence/identity, i+1/i+2, future tail, CANCEL/REPLACE/HALT and non-queued RMB remain engine owned; do not inject extra MOVE/ATTACK.
6. **Lua attack regression isolation:** with old BSC control reissue/rollback disabled in new mode, original MOVE→ATTACK activation/target identity cannot be overwritten by BSC. Separate original-engine ATTACK Hook needs independently evidenced native defect.
7. **Optional ATTACK→EXIT→ATTACK:** if implemented by proven native semantics, check engagement minimum, exit route, target viability and cancellation; otherwise mark DEFERRED rather than spoofing commands.
8. **Lifecycle/Win64:** thread ownership, reference counting, entity lifetime, model/formation restructuring, MinHook allocator failures, partial installation and quit; do not automatically require legacy 16-hook host.
9. **Fail closed:** unsupported EXE, missing ABI, invalid formation state or disabled patch preserves original WH3 behavior; no half-patched engine.
10. **Historical counterexamples:** H8 12:53 rollback and prior Lua route debt remain regressions to prevent in *new BSC*, not evidence of native model-level crowding mechanics.

## Final WH3 physical acceptance (only once after prior gates)

Observe and record soldier-level relative position, headings, assigned slot deviation and crowding in one card before/at/after queued guidepoint turns. Distinguish mixed soldier headings from legitimate temporary differential turning caused by obstacle avoidance. Aggregate unit velocity alone is insufficient. Test no extra pause/reissued commands in MOVE→ATTACK with legacy Lua Controller absent, then REPLACE and unit combat/cancel. Report STATIC/OFFLINE/WINDOWS/WH3 status separately, plus source, DLL/PACK and SHA manifest only after they actually exist.

**Current status:** N1 model/formation execution path unknown; no patch-ready exact RVA/ABI, no Windows or WH3 behavior pass. No repeated user gameplay testing during research, no premature Steam publication.


## 2026-10-24 — R74 Group roster writer verification

STATIC ORIGINAL EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: 88/88 instruction/opcode starts with GNU objdump, 12/12 direct E8, 9/9 PE UNWIND, 4 typed VTable entries. OFFLINE: 24/24 local tests including exact EXE and adversarial synthetic interleave. PUBLIC CI only focused 45 pins and 12 E8; private original EXE skipped. WINDOWS IN-GAME / WH3 GAMEPLAY: NOT RUN. Overlap, member identity generation and causal repair: NOT PROVEN. No Hook authorization. Complete R74 ZIP kept outside GitHub without licensed binary.


## 2026-10-26 R75 evidence grade and stopping gate

CURRENT EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: **17/17 decoded direct E8 call sites**, matched raw bytes, exact call destination, PE exception/unwind owner, GNU objdump instruction start. Local Python 21/21 including two full matching-EXE tests; synthetic schedule has no runtime evidentiary grade. GitHub public CI checks manifest and negative fixtures and SKIPs original game EXE. No Windows WH3 Hook or gameplay validation. The R75 ZIP contains complete local source/disassembly/evidence and R74 history. Neither no-race nor race is proved from these observations.


## 2026-10-26 R76 evidence / phase gate

EXACT PRIVATE EXE (9bd58c63...f42be496): 112 whole instructions + GNU objdump starts, 9 E8, 7 Jcc, 6 PE UNWIND owners, 2 typed member VTable slots. 27/27 local unittest including actual EXE+objdump; no EXE 25 PASS / 2 SKIP. PUBLIC GitHub subset: 44 pins, 8 E8, 5 conditional branches, 2 typed slots. Real game WH3 instance / Windows Hook / gameplay repair: NOT TESTED / NOT AUTHORIZED. Local full offline ZIP contains disassembly and full test logs, excluding the EXE.


## 2026-10-27 R77 — current build formation index + geometry test grades

**Original EXE static:** exact SHA 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496; 66 exact whole decoded opcode starts, 9 E8 destinations, 3 PE unwind boundaries, 1 ordinary member vtable slot. **Offline synthetic:** 3×3 grid negative controls for linear 180, 90+90, rigid 180, per-member phase offsets and kinematic R/H; 32/32 local tests including 2 private original EXE tests; public CI skips both without EXE. **Not achieved:** queued Shift hit in this A branch, specific strategy mode, final world goal same as record, actual member motion traces, game repair. ZIP kept out of GitHub (without game EXE). No in-game Hook authorized.


## 2026-10-27 R78 typed A Packet physical position chain

Private EXE SHA 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: 118 whole opcodes and llvm-objdump starts, 16 relative E8, 11 PE unwind functions, 3 constructor-linked member vtable slots, 36/36 local unittest including original EXE. Public CI includes 39 focus pins, 12 E8, 10 PE funcs and 3 virtual methods; original EXE case SKIP. Grade EXACT_EXE_STATIC_ONLY, NOT actual queued Shift trace, no safe Hook or gameplay patch. Full ZIP delivered separately without EXE.


## 2026-10-27 R79 nav goal provenance verification

Private matching EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: 98 original whole opcodes AND llvm-objdump true instruction starts; 11 PE UNWIND function bounds; all 8 direct E8 call sites to setter 0x0311E5DC (7 owners), PE float 0.01f. Local 34/34 tests including exact binary. Public GitHub subset: 31 pins, 8 E8, 11 function bounds; original licensed EXE SKIP. Synthetic dedup protocol cannot claim gameplay. Full offline ZIP holds remaining pins/disassemblies plus previous R78. No Hook or gameplay patch authorized.


## 2026-10-27 R80 original EXE goal selector provenance

EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496, ImageBase 0x140000000: 98/98 original machine instructions and llvm-objdump instruction starts, 8/8 E8, 10/10 Jcc, 5/5 PE unwind ranges; 37/37 local tests including original licensed EXE and re-disassembly. Public CI covers focus 58 sites / 6 calls / 3 Jcc / 5 PE functions; private EXE skipped. No WH3 runtime, safe Hook or gameplay patch. Complete archive R80 ZIP includes local audit and R79 history without game binary.


## 2026-10-27 R81 exact original EXE context provenance and negative aliases

Original Win64 EXE sha256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: **85/85** whole instruction bytes and llvm-objdump start sites, **5/5** direct E8, **9/9** PE unwind functions, **33/33** local unittest including original EXE and re-disassembly. Public GitHub evidence contains 68 focus pins/5 calls/9 owner intervals; licensed game EXE case SKIP. No actual Shift same-generation instance or game Hook proof. Full R81 ZIP and nested R80 history delivered separately; never distribute licensed EXE.


## 2026-10-27 R82 original EXE Root/member/Group provenance evidence

Private original EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: 43/43 original machine opcode + LLVM llvm-objdump instruction starts, 8/8 E8 edges, eight PE UNWIND owner ranges and one leaf without unwind; 22/22 local tests including two original-EXE checks. Public CI uses 43 pins, exact SHA/PE checker and synthetic negative tests, skips its private-EXE test. Game runtime Shift same-epoch context and crowding causality unproven. Complete R82 ZIP contains nine ASM excerpts, strict private evidence and R81 archive without game EXE.


## 2026-10-27 R83 exact original EXE and scoped negative evidence

Private Win64 WH3 EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496, 232531920 bytes: **49/49 actual original instruction bytes plus llvm-objdump starts**, 5/5 E8 edges, 9 PE UNWIND intervals and 1 bound leaf, 22/22 private local tests including EXE and actual disassembly; public CI exercises 49 focus pins/5 calls and skips original EXE. The full PE section scan was TIME-BOUNDED and INCOMPLETE: it was **not** used for any assertion of no global writers. Valid negative scope limited to ten typed function intervals, with distinct-object and single-byte alias disqualifiers. No WH3 runtime/Shift identity/gameplay patch proof. ZIP: BSC_R83_ROOT_MEMBER_CONTEXT_CONTINUITY_STOP_20261027.zip, excluding game EXE.


## 2026-10-27 R84 typed candidate reference evidence

Exact private EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: 55 exact original whole instruction starts + byte guards, 4 E8 call targets, 7 PE unwind owners, ordinary member vtable slot +0x4A0; builder has 7 typed reads of `controller+0x20` and 0 direct writes in bounded disassembly. 25/25 actual local tests (2 original EXE/llvm-objdump), public CI skips private EXE test. Full R84 ZIP includes ASM, exact-file result, SHA manifest and R83 history without redistributing game executable. No runtime causality proof.


## 2026-10-27 R85 explicit negative type distinction

Matching private WH3 EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: 49 original whole machine instructions and true LLVM instruction starts; 4/4 E8; 10/10 PE unwind function ranges; ordinary member vtable +0x4A0; local 26/26 unittest PASS including original EXE tests. Public CI validates 49 pins/4 E8/10 PE bounds and skips the licensed EXE test. Evidence distinguishes ordinary member pointer from an unrelated 24-byte vector header at the same numeric offset; no claim of exhaustive indirect-writer census or queued Shift causality. Full R85 offline ZIP excludes commercial EXE and nests R84 history.


## 2026-10-30 R86 — exact original EXE fields and independent spatiotemporal geometry

Private user EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496 (232531920B): **51/51 whole instruction opcodes plus original llvm-objdump real starts**, 4/4 direct E8, 4/4 conditional Jcc, 5/5 PE unwind functions, **47/47 original-EXE local unittest**. Without EXE: 46 PASS / 1 SKIP. Public GitHub subset: 28 native pins, 4 E8, 4 Jcc and 5 owner bounds, plus executed synthetic geometry tests. GitHub Actions run 41048454110: **1506 tests total, 1395 PASS, 111 SKIP**, original licensed EXE absent. Full offline ZIP BSC_R86_SPATIOTEMPORAL_CROWDING_DIAGNOSTICS_20261030.zip includes 51 full native pins, five bounded disassemblies, exact SHA fail-closed reader, 47 tests, 7 simulated cases, CSV input CLI and nested R85 ZIP, and has SHA verified contents; no copyrighted game EXE. Neither synthetic traces nor PE bytes constitute real-game causality.


## 2026-10-30 R87 native steering contact versus motor verification

Original licensed matching EXE SHA256 9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496: **128/128 full instruction bytes + LLVM true instruction starts, 8/8 E8, 15/15 Jcc, 5/5 PE unwind boundaries; 43/43 local tests including original EXE**. Public GitHub subset 76 pins/6 calls/11 branches/5 PE ranges and 27 new CI tests; one EXE check skipped. Actual GitHub Actions run 41054040394: **1533 total, 1421 PASS, 112 SKIP**, result success. Local R87 ZIP contains 128 original exact pins, five bounded ASM regions, local/public test logs, exact EXE audit and nested complete R86 archive; game EXE excluded. No real-game same-unit/Shift causality or safe live hook proven.
