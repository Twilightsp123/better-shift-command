# BSC R99 — 原生 MOVE 构造序号、环形槽位身份与调度前重建（2026-11-29）

## 决策：停止无界调度器逆向

**SEARCH_CANDIDATE=false；ROOT_CAUSE_PROVEN=false；GAMEPLAY_FIX_PROVEN=false。** 找到两个有具体判别意义的机制，但没有同一次实际 Shift 折返的首个成员运动异常数据，不能宣称已定位根因。禁止继续把找到更多调度层级当作进展。没有运行 WH3、读取实时进程或安装 Hook。

输入原 EXE 232531920 bytes，SHA256 `9bd58c63bd7fc5c9909b3d3d9b6b7a6ae4eac784369bf91a9e53c3e9f42be496`，AMD64，ImageBase `0x140000000`，TimeDateStamp `0x6acec6f4`。下文地址均为 RVA。

## 1. 实际构造序号，不再只凭裸指针识别 MOVE slot

`0x030377C2` 调用原生 queue allocator `0x02F5540C`，返回队列项。`0x030377D2` 将构造地址设为 entry+0x18，`0x030377E5` 传 RDX=entry，`0x030377E8` 调 MOVE constructor `0x0300E170`。其 `0x0300E180` 调基础构造叶函数 `0x0300D8C8`，之后安装具体 MOVE vtable `0x0390DD00`。

基础构造器：
- `0x0300D8D5` 取 entry+0x08 的 Root；`0x0300D8D9/DD` 取 Root+0x38 的 C 及 `[C+0x440]` 的控制对象 G。
- `0x0300D8E4` 取 G+0x9C 的 DWORD 旧值；`0x0300D8EB/EF` 加1写回 G+0x9C；`0x0300D8FA` 将旧值保存到 MOVE slot+0x08。
- `0x0300D911` 将 entry+0x118 设置为1。

这是**构造序号候选**，同一控制对象顺序执行、没有回绕/重置/其它写入时可区分不同构造。它不是已证明的线程安全全局 ID 或每次内部路线段切换的 generation。没有证明所有运行期 writer、复位及计数并发语义。shortTask 保存的是可变 slot 字段地址，不是已证明同时保存了这个序号。

## 2. task+0x80 可以映射到 40 个内嵌槽位

Ring 基址 Root+0x288，entry 步长0x120，容量40（`0x02F55473/77`；`0x02F54D35/3B/41`）；`Root+0x2F88` count、`Root+0x2F8C` head。MOVE slot 是 entry+0x18；`0x0302AEDB` 取得 &slot+0xA0，经 `0x0302B191` 描述符+0x50、`0x02F3179C/C8` 复制到 task+0x30 起始记录，`0x02F318EB/EF` 最终写 task+0x80。`task+0x08` 存 Root (`0x02F31791`)。

因而仅对合法的这一构造链：alias = Root + 0x340 + index * 0x120，0<=index<40。

对预先取得且来源可信的数据可计算 index，检查 `(index-head)%40<count`、entry+0x118、具体 MOVE vtable、Root 和控制对象身份，以及创建时构造序号 vs 当前序号。这个比较可以否定一部分“相同地址仍是原命令”的假设。**非队列头不必然是异常；即使全部相等也不能证明对象生存期或内部 route leg 相同。** 该序号只能作为跨事件关联的一项条件。

清退原码 `0x02F54D0C→0x02F3F0FC` 在 entry+0x118==1 时调用 slot vtable+0x00，随后清 live byte；MOVE vtable+0x00 为 `0x030116E0`，经 `0x030116EF→0x0300F3F8` 有条件减少 state+0x18 引用计数并更换 slot vtable。此叶函数没有直接清空 slot+0xA0；新 MOVE constructor `0x0300E19B` 清空该字段。**不是已证明的悬垂指针缺陷**，因为未审计所有其它任务清退及同步。

## 3. 调度前存在条件性原生队列重建

Root 更新 `0x0304874C` 的同一调用栈：`0x0304886D` 取 Root+0x278，`0x03048874 E8→0x03049440`，然后 `0x03048879/80` 才调同一个 Root 的 arena scheduler `0x03048624`。已核实队列处理函数不是纯查询：

- count非零，当前 slot+0x39 为0，`vtable+0x98` 取当前状态；具体 MOVE 的此槽指向 `0x008F0CB0`，返回 slot+0xA0。
- state 非空且 state+0x20==4、state+0x24 非零、state+0x25 非零；在 state+0x150 关联节点链中找到不等于 state+0x158 且 node+0x10A 非零的节点；当前 Group+0x8C8 非零。前述门槛均为原码控制条件，未命名其真实 gameplay 语义。
- `0x03049519` 增加 state+0x18 引用计数；`0x03049520→0x02F3EFBC` 循环 pop 清除当前队列（并非 Lua）；后续从 Group 尾部相关对象 virtual+0xA0 或另一函数取得候选路线节点。
- `0x030495A5` 取得节点位置记录，`0x030495B4→0x02D29A10` 构造描述符。真实 leaf 不修改 R8，传入 R8B=1，`0x030495BC` 复制到 R9B，`0x030495C5→0x030374CC` 调原生 MOVE issuer（append=1）。另一 fallback `0x03049624/2C/35` 也明确传 append=1。不能仅凭内部 append 判定玩家 Shift。
- 另一个条件分支在 count>1 时经当前 slot vtable+0x40、下一 slot vtable+0x38/+0x48 有条件进行原生状态交接，`0x030496B5` pop 当前 slot、`0x030496C0` 清退相关 arena、`0x030496CF` 重置 Group 的 B 路线状态。不能把所有分支并为一次必然执行的流程。

H99 可证伪假说：若实际折返时发生这类原生队列重构或状态交接，且部分成员目标仍属于先前阶段，则应在相应条件分支之后、成员间距异常之前观测到世界目标/运动阶段分歧。若异常区间没有该分支命中，或相关目标始终一致，应排除该假说。当前没有实例数据，不能强制跳过此分支，否则可能破坏路线恢复及原生队列。

## 4. 外层所有权的有界止损

在全可执行 PE 节做 E8 rel32 候选扫描并用 LLVM 真指令边界核实，目标 `0x0304874C` 共有 5 个直接调用点：`0x02DDBFF7`、`0x02DDC036`、`0x02DDC068`、`0x02DDC0A6`（同一外层函数 `0x02DDBDB0` 的四个容器遍历路径），以及 `0x030BE4EE`（另一函数 `0x030BE308` 的条件路径）。四组数组为外层对象 +0x168/+0x164、+0x1B0/+0x1AC、+0x178/+0x174、+0x1C0/+0x1BC。仅证明各局部直接调用顺序，不能证明任一调用栈是唯一工作线程、Root/Group/member 跨线程生存期有保障。外层还有条件性内部 MOVE 调用 `0x030BE3EA`，R9D=0。

**停止继续追任意调度器上游。** 当前 blocker 是同一真实 Shift 样本的任务/目标/运动因果，继续枚举调度层不能代替动态证据。R99 新序号检查不能自动授权 Hook。后续若采用观测器，必须保持既定对象寿命、同步、Win64 ABI/SEH 与兼容性门槛，最多一次综合诊断及一次安全补丁比较。不要求用户重新证明已知缺陷。V3 旧报告确认 35–43s 的渐进折返有严重近距，但原始 JSONL 未能在本会话取回；旧版本 V3 地址不能套用当前 EXE。

## 5. 验证与资源

真实 EXE 静态验证：20 段受限 LLVM 反汇编范围（15 个 PE unwind 函数，5 个明确叶函数范围）、110/110 完整 opcode 与 LLVM 指令起点、24/24 E8、6/6 vtable 入口、5 个 Root 更新直接调用点。20/20 本地 unittest；无商业 EXE 18 PASS/2 SKIP。离线负对照含全部40槽、回绕、空队列、满队列、序号变化、上下文变化、错误类型和篡改 E8 目标。

`slot_identity.py` 只处理预先捕获的数值；`audit.py` 复核冻结 manifest、原始 EXE SHA/PE、LLVM 指令起点及调用目标。运行：`python audit.py /path/Warhammer3.exe`；`BSC_R99_GAME_EXE=/path/Warhammer3.exe python -m unittest -v test_r99`。没有实机采样工具、没有 gameplay 补丁。R98 原始 ZIP 本会话无法取得 backing bytes，故不包含该历史 ZIP；GitHub 研究分支存续。绝不分发商业游戏 EXE。