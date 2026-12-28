// Better Shift Command (BSC) v4.2 — Method 1 Sharp-Turn Fix + Native Shift ATTACK -> EXIT MOVE (7.0s)
// Target: Warhammer3.exe (SHA256 1cc5f0d2..., TimeDateStamp=0x6B12164D, SizeOfImage=0x0FCEF000)
//
// Six surgical, version-guarded hooks (all RIP-free prologues, zero OrderHead / MOVE reissue / Lua):
//   Hook 1 (Layer 3): corridor_slot_engine (RVA 0x030BCB18, 15B)
//       - Stops corridor backtracking across sharp bends (> ~70 deg Quad->Quad or through sharp wedges)
//       - Emits unclamped parallel ranks (polygon counts +0x58/+0x64 zeroed on stack copy) via CA's builder->vt[0]
//       - Protects Rank 0 -> Rank 1 spacing against quad_placer_38 rem_off==0 edge case
//   Hook 2 (Layer 2/3): group_dispatch (RVA 0x0328F664, 18B)
//       - Unified 12m corner-commit state machine + native full uncrossing slot_reassign (0x1430B556C, param_2=1)
//         ONCE per sharp bend so back rank immediately becomes front rank (0 X-crossings), zero corner stall
//       - Conservative airborne guard: bypasses flying units (UnitRoot + 0x154 != 0) across Hooks 1/2/4/5
//   Hook 3 (Layer 2): task_pre2 (RVA 0x032745F4, 17B)
//       - Advances base cursor via active (non-detached) front-rank p25 progress (no single-leader freeze)
//       - Premature hairpin-jump guard: prevents 0x142F48B28 & vanilla task_pre2 from teleporting across a
//         > ~70 deg turn onto a parallel return leg while > 12m before the corner; clamps onto current seg
//   Hook 4 (Layer 4): seg_lookup (RVA 0x03272988, 16B)
//       - Suppresses Stage-1 exit-edge bunching on bends > ~70 deg (dot < 0.35), skipped wedges, or backward slots
//   Hook 5 (Layer 1/3 bridge — Method 1): route_eval (RVA 0x02F4B56C, 16B, ONLY 2 stack-local callers)
//       - When a lookahead cursor lands on a sharp (> ~70 deg) zero-radius hinge wedge, skips directly onto
//         the next straight Quad segment with smooth 0.35x progress carry, eliminating wedge-apex crush
//         while leaving 0..45 deg gentle curves 100% vanilla
//   Hook 6 (Order Queue — P2 Shift ATTACK -> EXIT MOVE 7.0s): order_queue_ticker (RVA 0x03022EA8, 15B)
//       - Tracks genuine per-target melee engagement directly via Group+0xCF0 (rebuilt every 100ms battle tick
//         from physical soldier weapon-reach contact — zero melee=true 1.5s-5s lag, zero chase time!)
//       - Strictly scoped by (UnitRoot, order_serial) -> manual RMB cancels instantly, 2nd charge starts at 0ms
//       - On 7.0s verified contact with queued MoveOrder next (single pass, no looping), executes CA's native
//         3-step teardown (arena_clear -> group_stop_reset -> group_member_stop) before popping AttackOrder,
//         eliminating the historical SC5 sticky-melee gap while preserving all subsequent Shift waypoints!
//
// Thread-safe suspend/resume install & byte-exact hot-uninstall. Zero disk EXE modification.

#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <atomic>
#include <vector>

namespace bsc_v4 {

// ============================================================================
// 1. Multi-Build Address Profile Table (BuildProfile[])
//    To support a new Warhammer3.exe patch:
//      1) Run `python tools/port_new_wh3_build.py <path/to/new/Warhammer3.exe>`
//      2) Append the generated BuildProfile entry to kBuildProfiles[] below
//      3) Run test_offline_v4_2.exe + verify_dll_exports_v4_2.py + build_native_pack.py
// ============================================================================
struct BuildProfile {
    const char* id;
    uint32_t    timestamp;
    uint32_t    size_of_image;
    // 6 Hooked target RVAs
    uintptr_t   rva_corridor_slot_engine;
    uintptr_t   rva_group_dispatch;
    uintptr_t   rva_task_pre2;
    uintptr_t   rva_seg_lookup;
    uintptr_t   rva_route_eval;
    uintptr_t   rva_order_queue_ticker;
    // 4 Return RVAs inside group_dispatch for seg_lookup call-site identification
    uintptr_t   rva_ret_leader_1;
    uintptr_t   rva_ret_leader_2;
    uintptr_t   rva_ret_nonleader_1;
    uintptr_t   rva_ret_nonleader_2;
    // Native CA helper / VTable / clock RVAs
    uintptr_t   rva_resolve_world_pos;
    uintptr_t   rva_get_group_speed;
    uintptr_t   rva_lookahead_radius;
    uintptr_t   rva_route_is_complete;
    uintptr_t   rva_slice_free;
    uintptr_t   rva_slot_reassign;
    uintptr_t   rva_route_project_member;
    uintptr_t   rva_cursor_cmp;
    uintptr_t   rva_heading_table;
    uintptr_t   rva_arena_clear;
    uintptr_t   rva_group_stop_reset;
    uintptr_t   rva_group_member_stop;
    uintptr_t   rva_global_tick_ms;
    uintptr_t   rva_vtable_attack_order;
    uintptr_t   rva_vtable_move_order;
    uintptr_t   rva_vtable_melee_shorttask;
};

static constexpr BuildProfile kBuildProfiles[] = {
    {
        /* id */                       "wh3-1cc5f0d2-ts6B12164D",
        /* timestamp */                0x6B12164Du,
        /* size_of_image */            0x0FCEF000u,
        /* rva_corridor_slot_engine */ 0x030BCB18u,
        /* rva_group_dispatch */       0x0328F664u,
        /* rva_task_pre2 */            0x032745F4u,
        /* rva_seg_lookup */           0x03272988u,
        /* rva_route_eval */           0x02F4B56Cu,
        /* rva_order_queue_ticker */   0x03022EA8u,
        /* rva_ret_leader_1 */         0x0328FC9Du,
        /* rva_ret_leader_2 */         0x0328FCDBu,
        /* rva_ret_nonleader_1 */      0x03290002u,
        /* rva_ret_nonleader_2 */      0x0329003Du,
        /* rva_resolve_world_pos */    0x02F6AE44u,
        /* rva_get_group_speed */      0x030BB2BCu,
        /* rva_lookahead_radius */     0x032792CCu,
        /* rva_route_is_complete */    0x0327D974u,
        /* rva_slice_free */           0x02E25AACu,
        /* rva_slot_reassign */        0x030B556Cu,
        /* rva_route_project_member */ 0x02F48B28u,
        /* rva_cursor_cmp */           0x02F64804u,
        /* rva_heading_table */        0x03E903E0u,
        /* rva_arena_clear */          0x02FA718Cu,
        /* rva_group_stop_reset */     0x030B004Cu,
        /* rva_group_member_stop */    0x030B5DF4u,
        /* rva_global_tick_ms */       0x03D0F288u,
        /* rva_vtable_attack_order */  0x03910E18u,
        /* rva_vtable_move_order */    0x03912238u,
        /* rva_vtable_melee_shorttask*/0x03AC6000u,
    },
};

static inline const BuildProfile* find_build_profile(uint32_t timestamp, uint32_t size_of_image) {
    for (const auto& p : kBuildProfiles) {
        if (p.timestamp == timestamp && p.size_of_image == size_of_image) {
            return &p;
        }
    }
    return nullptr;
}

// Default (primary) build aliases for offline test compatibility
static constexpr uint32_t  EXPECTED_TIMESTAMP          = kBuildProfiles[0].timestamp;
static constexpr uint32_t  EXPECTED_SIZE_OF_IMAGE      = kBuildProfiles[0].size_of_image;
static constexpr uintptr_t RVA_CORRIDOR_SLOT_ENGINE    = kBuildProfiles[0].rva_corridor_slot_engine;
static constexpr uintptr_t RVA_GROUP_DISPATCH          = kBuildProfiles[0].rva_group_dispatch;
static constexpr uintptr_t RVA_TASK_PRE2               = kBuildProfiles[0].rva_task_pre2;
static constexpr uintptr_t RVA_SEG_LOOKUP              = kBuildProfiles[0].rva_seg_lookup;
static constexpr uintptr_t RVA_ROUTE_EVAL              = kBuildProfiles[0].rva_route_eval;
static constexpr uintptr_t RVA_ORDER_QUEUE_TICKER      = kBuildProfiles[0].rva_order_queue_ticker;
static constexpr uintptr_t RVA_RET_LEADER_1            = kBuildProfiles[0].rva_ret_leader_1;
static constexpr uintptr_t RVA_RET_LEADER_2            = kBuildProfiles[0].rva_ret_leader_2;
static constexpr uintptr_t RVA_RET_NONLEADER_1         = kBuildProfiles[0].rva_ret_nonleader_1;
static constexpr uintptr_t RVA_RET_NONLEADER_2         = kBuildProfiles[0].rva_ret_nonleader_2;

// Exact verified RIP-free prologues from Ghidra 12.2
static constexpr uint8_t PROLOGUE_CORRIDOR_SLOT_ENGINE[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10,
    0x48, 0x89, 0x74, 0x24, 0x18,
    0x48, 0x89, 0x7C, 0x24, 0x20
};

static constexpr uint8_t PROLOGUE_GROUP_DISPATCH[18] = {
    0x48, 0x8B, 0xC4,
    0x88, 0x50, 0x10,
    0x55, 0x53, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57
};

static constexpr uint8_t PROLOGUE_TASK_PRE2[17] = {
    0x40, 0x53,
    0x48, 0x83, 0xEC, 0x20,
    0x4C, 0x8B, 0xC1,
    0x48, 0x8D, 0x59, 0x60,
    0x48, 0x83, 0xC1, 0x30
};

static constexpr uint8_t PROLOGUE_SEG_LOOKUP[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08,
    0x57,
    0x48, 0x83, 0xEC, 0x20,
    0x49, 0x8B, 0xD8,
    0x48, 0x8B, 0xFA
};

static constexpr uint8_t PROLOGUE_ROUTE_EVAL[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08,  // MOV [RSP+0x08], RBX
    0x57,                          // PUSH RDI
    0x48, 0x83, 0xEC, 0x40,        // SUB RSP, 0x40
    0x48, 0x8B, 0xDA,              // MOV RBX, RDX
    0x48, 0x8B, 0xF9               // MOV RDI, RCX
};

static constexpr uint8_t PROLOGUE_ORDER_QUEUE_TICKER[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08,  // MOV [RSP+0x08], RBX
    0x48, 0x89, 0x74, 0x24, 0x10,  // MOV [RSP+0x10], RSI
    0x57,                          // PUSH RDI
    0x48, 0x83, 0xEC, 0x20         // SUB RSP, 0x20
};

// ============================================================================
// 2. Verified Struct Layouts & Thresholds
// ============================================================================
struct RouteCursor {
    void*    route; // +0x00
    void*    seg;   // +0x08
    float    t;     // +0x10
    uint32_t pad;   // +0x14
};
static_assert(sizeof(RouteCursor) == 24, "RouteCursor must be 24 bytes");

struct RankEmitDesc {
    void*    slice;        // +0x00
    uint8_t  flag_90;      // +0x08
    uint8_t  pad0[7];
    void*    seg_geom;     // +0x10
    float    center_x;     // +0x18
    float    center_z;     // +0x1C
    float    right_x;      // +0x20
    float    right_z;      // +0x24
    float    width;        // +0x28
    uint16_t heading_u16;  // +0x2C
    uint16_t pad1;
    int32_t  rem_soldiers; // +0x30
    int32_t  pad2;
};
static_assert(offsetof(RankEmitDesc, flag_90)      == 0x08, "offset mismatch");
static_assert(offsetof(RankEmitDesc, seg_geom)     == 0x10, "offset mismatch");
static_assert(offsetof(RankEmitDesc, center_x)     == 0x18, "offset mismatch");
static_assert(offsetof(RankEmitDesc, right_x)      == 0x20, "offset mismatch");
static_assert(offsetof(RankEmitDesc, width)        == 0x28, "offset mismatch");
static_assert(offsetof(RankEmitDesc, heading_u16)  == 0x2C, "offset mismatch");
static_assert(offsetof(RankEmitDesc, rem_soldiers) == 0x30, "offset mismatch");

// Verified offsets inside RouteSegment
static constexpr size_t SEG_OFF_PREV            = 0x08; // void*
static constexpr size_t SEG_OFF_NEXT            = 0x10; // void*
static constexpr size_t SEG_OFF_TYPE            = 0x18; // int32 (0=Quad, 1/2=Wedge; verified by 0x142F4B5A4 -> 0x1430B100C)
static constexpr size_t SEG_OFF_SP_INLINE_CNT   = 0x88; // int32
static constexpr size_t SEG_OFF_SP_HEAP_CNT     = 0x94; // int32
static constexpr size_t SEG_OFF_EXIT_TANGENT_X  = 0xA8; // float
static constexpr size_t SEG_OFF_EXIT_TANGENT_Z  = 0xAC; // float
static constexpr size_t SEG_OFF_WIDTH_BC        = 0xBC; // float
static constexpr size_t SEG_OFF_EXIT_X          = 0xCC; // float
static constexpr size_t SEG_OFF_EXIT_Z          = 0xD0; // float
static constexpr size_t SEG_OFF_ENTRY_X         = 0xD4; // float
static constexpr size_t SEG_OFF_ENTRY_Z         = 0xD8; // float
static constexpr size_t SEG_OFF_BACK_X          = 0xDC; // float (-fwd_x)
static constexpr size_t SEG_OFF_BACK_Z          = 0xE0; // float (-fwd_z)
static constexpr size_t ROUTE_OFF_UNIT_ROOT     = 0x50; // void* (UnitRoot*, verified in 0x142F6C9AC / 0x142F6CBCC)
static constexpr size_t ROUTE_OFF_WIDTH_A8      = 0xA8; // float

// Verified offsets inside Placer (QuadPlacer / WedgePlacer)
static constexpr size_t PLACER_OFF_TYPE         = 0x08;
static constexpr size_t PLACER_OFF_HEADING_U16  = 0x0C;
static constexpr size_t PLACER_OFF_ENTRY_X      = 0x18;
static constexpr size_t PLACER_OFF_ENTRY_Z      = 0x1C;
static constexpr size_t PLACER_OFF_SEG_GEOM     = 0x20;
static constexpr size_t PLACER_OFF_RIGHT_X      = 0x98;
static constexpr size_t PLACER_OFF_RIGHT_Z      = 0x9C;
static constexpr size_t PLACER_OFF_WIDTH_QUAD   = 0xA8;
static constexpr size_t PLACER_OFF_MARGIN       = 0xB4;
static constexpr size_t PLACER_OFF_MAX_WIDTH    = 0xB8;
static constexpr size_t PLACER_OFF_BACK_X       = 0xCC;
static constexpr size_t PLACER_OFF_BACK_Z       = 0xD0;
static constexpr size_t PLACER_OFF_WIDTH_WEDGE  = 0xE0;

// Verified offsets inside Group / UnitRoot / Task / Member
static constexpr size_t GROUP_OFF_COUNT         = 0x24;
static constexpr size_t GROUP_OFF_MEMBERS       = 0x28;
static constexpr size_t GROUP_OFF_UNIT_ROOT     = 0xA10; // void* (UnitRoot*, verified in 0x1430B626C / 0x143288C08)
static constexpr size_t GROUP_OFF_FORMATION     = 0xB30;
static constexpr size_t GROUP_OFF_CF0_COUNT     = 0xD04; // uint32_t real-time engaged enemy unit count (rebuilt every 100ms tick by 0x1430B4688)
static constexpr size_t GROUP_OFF_CF0_DATA      = 0xD08; // GroupContactEntry* (16B each: { UnitRoot* target; uint32_t members; uint32_t ticks; })
static constexpr size_t ROOT_OFF_AIRBORNE_STATE = 0x154; // int32 (!=0 for airborne/flying, verified in 0x1430B626C / 0x14328E1A0)
static constexpr size_t ROOT_OFF_GROUP          = 0x32F8;// Group* (verified in 0x143023E34 / 0x143010328)
static constexpr size_t TASK_OFF_GROUP          = 0x08;
static constexpr size_t TASK_OFF_ROUTE          = 0x30;
static constexpr size_t TASK_OFF_MOVE_MODE      = 0x48;
static constexpr size_t TASK_OFF_CURSOR         = 0x60;
static constexpr size_t TASK_OFF_AT_END         = 0x78;
static constexpr size_t MEMBER_OFF_POS_X        = 0x88;  // float (world X, verified in 0x1430B626C)
static constexpr size_t MEMBER_OFF_POS_Y        = 0x8C;  // float (world Y / height)
static constexpr size_t MEMBER_OFF_POS_Z        = 0x90;  // float (world Z, verified in 0x1430B626C)
static constexpr size_t MEMBER_OFF_HEADING_U16  = 0xB0;
static constexpr size_t MEMBER_OFF_DETACHED     = 0x24C;

// Verified offsets inside UnitRoot Order Queue (queue_ctx = UnitRoot + 0x278)
static constexpr size_t QUEUE_OFF_UNIT_ROOT     = 0x00;
static constexpr size_t QUEUE_OFF_ARENA         = 0x08;
static constexpr size_t QUEUE_OFF_SLOTS         = 0x10;
static constexpr size_t QUEUE_CAPACITY          = 40;
static constexpr size_t QUEUE_SLOT_STRIDE       = 0x120;
static constexpr size_t QUEUE_OFF_COUNT         = 0x2D10; // UnitRoot + 0x2F88
static constexpr size_t QUEUE_OFF_HEAD          = 0x2D14; // UnitRoot + 0x2F8C
static constexpr size_t QUEUE_OFF_NEW_ORDER_FLG = 0x2D1C; // uint16_t (UnitRoot + 0x2F94/+0x2F95): triggers FUN_143021c9c NewPlayerOrder (0x1F58) -> exits 0x3C78 melee FSM!
static constexpr size_t SLOT_OFF_ORDER          = 0x18;
static constexpr size_t SLOT_OFF_IS_COMPLETE    = 0x38;   // order + 0x20
static constexpr size_t SLOT_OFF_ACTIVE_TICKS   = 0x3C;   // order + 0x24 (uint32_t ticks active)
static constexpr size_t SLOT_OFF_VALID          = 0x118;
static constexpr size_t SLOT_OFF_STARTED        = 0x119;
static constexpr size_t ORDER_OFF_SERIAL        = 0x08;   // uint32_t monotonic serial ([BattleCtx+0x9C]++)
static constexpr size_t ORDER_OFF_MOVE_POS_REC  = 0x40;   // WorldPosRec for MoveOrder (resolved via resolve_world_pos)
static constexpr size_t ORDER_OFF_ATTACK_TARGET = 0x40;   // UnitRoot* target_root
static constexpr size_t ORDER_OFF_ATTACK_BLDG   = 0x48;   // building/wall ptr (==0 for field unit attack)
static constexpr size_t ARENA_OFF_TASK_RECS     = 0x200;  // 16B records { void* task; uint64_t sz; }
static constexpr size_t ARENA_OFF_TASK_COUNT    = 0x240;  // uint32_t

struct GroupContactEntry {
    void*    target_unit;     // +0x00
    uint32_t engaged_members; // +0x08
    uint32_t engaged_ticks;   // +0x0C
};
static_assert(sizeof(GroupContactEntry) == 16, "GroupContactEntry must be 16 bytes");

// Unified geometric thresholds (audited against CA's exact zero-radius hinge wedge & live PSS captures)
static constexpr float L1_WEDGE_SKIP_DOT_THRESH =  0.35f; // skip > ~70 deg (90/135/180) zero-radius hinge wedges; keep 0..45 deg vanilla
static constexpr float L1_WEDGE_CARRY_SCALE     =  0.35f; // carry traversed outer-arc progress smoothly onto next_q (0.35x = centerline speed)
static constexpr float L3_ANTIFOLD_DOT_THRESH   =  0.35f; // cut > ~70 deg bends & sharp wedges (0..45 deg gentle curves 100% untouched)
static constexpr float L3_HAIRPIN_FORCE_THRESH  = -0.15f; // > ~98.6 deg hairpin: always cut backtracking
static constexpr float L2_REASSIGN_DOT_THRESH   =  0.35f; // native full reassign on bends > ~70 deg
static constexpr float L2_CORNER_COMMIT_DIST_M  = 12.0f;  // unified corner-commit & hairpin-guard distance (~1 unit depth)
static constexpr float L4_SHARP_DOT_THRESH      =  0.35f; // suppress Stage-1 exit-edge bunching on bends > ~70 deg or skipped wedges
static constexpr float L4_BACKWARD_SLOT_MARGIN  = -2.0f;
static constexpr int   L3_MAX_EXTRAP_RANKS      =  32;
static constexpr float PI_F                     = 3.14159265358979323846f;

// ============================================================================
// 3. Telemetry & Runtime State
// ============================================================================
struct Telemetry {
    std::atomic<uint64_t> l1_route_eval_calls{0};
    std::atomic<uint64_t> l1_wedge_skips{0};
    std::atomic<uint64_t> l1_wedge_kept_gentle{0};
    std::atomic<uint64_t> l1_wedge_kept_special{0};
    std::atomic<uint64_t> l3_calls{0};
    std::atomic<uint64_t> l3_fold_cuts{0};
    std::atomic<uint64_t> l3_extrap_ranks{0};
    std::atomic<uint64_t> l3_wall_rollbacks{0};
    std::atomic<uint64_t> l3_fallback_legacy{0};
    std::atomic<uint64_t> l2_dispatch_calls{0};
    std::atomic<uint64_t> l2_reassign_triggers{0};
    std::atomic<uint64_t> l2_reassign_skip_special{0};
    std::atomic<uint64_t> l2_pre2_calls{0};
    std::atomic<uint64_t> l2_cursor_advances{0};
    std::atomic<uint64_t> l4_calls_total{0};
    std::atomic<uint64_t> l4_diff_seg_pairs{0};
    std::atomic<uint64_t> l4_skipped_sharp{0};
    std::atomic<uint64_t> l4_skipped_backward{0};
    std::atomic<uint64_t> l4_kept_special{0};
    std::atomic<uint64_t> l4_kept_normal{0};
    std::atomic<uint64_t> l2_hairpin_jumps_blocked{0};
    std::atomic<uint64_t> airborne_skips{0};
    std::atomic<uint64_t> l6_queue_ticks{0};
    std::atomic<uint64_t> l6_attack_tracked{0};
    std::atomic<uint64_t> l6_attack_engaged_ticks{0};
    std::atomic<uint64_t> l6_attack_exits_triggered{0};
    std::atomic<uint64_t> l6_move_to_attack_handoffs{0};
};

static Telemetry g_stats;

static std::atomic<bool> g_installed{false};
static std::atomic<bool> g_enabled{false};
static std::atomic<bool> g_en_l3{true};
static std::atomic<bool> g_en_l2_reassign{true};
static std::atomic<bool> g_en_l2_cursor{true};
static std::atomic<bool> g_en_l4{true};
static std::atomic<bool> g_en_l1_wedge_skip{true};
static std::atomic<bool> g_en_l6_attack_exit{true};
static std::atomic<bool> g_en_l6_move_to_attack{true};
static std::atomic<uint32_t> g_attack_exit_hold_ms{7000u}; // 7.0 seconds verified battle model time
static std::atomic<int>  g_last_error{0};

static uintptr_t g_module_base = 0;
static const BuildProfile* g_active_profile = nullptr;
static uintptr_t g_ret_leader_1    = RVA_RET_LEADER_1;
static uintptr_t g_ret_leader_2    = RVA_RET_LEADER_2;
static uintptr_t g_ret_nonleader_1 = RVA_RET_NONLEADER_1;
static uintptr_t g_ret_nonleader_2 = RVA_RET_NONLEADER_2;

using CorridorSlotEngineFn  = void     (__fastcall*)(void* slice, int rem, void** builder);
using GroupDispatchFn       = void     (__fastcall*)(void* task, uint8_t force_flag);
using TaskPre2Fn            = void     (__fastcall*)(void* task);
using SegLookupFn           = void*    (__fastcall*)(uint64_t rcx_unused, const float* pt_xz, void* start_seg);
using RouteEvalFn           = void*    (__fastcall*)(void* route, RouteCursor* cur);
using OrderQueueTickerFn    = void     (__fastcall*)(void* queue_ctx);

using ResolveWorldPosFn     = float*   (__fastcall*)(void* pos_rec, float* out_xyz4);
using GetGroupSpeedFn       = float    (__fastcall*)(void* group, uint32_t mode, uint32_t zero);
using LookaheadRadiusFn     = float*   (__fastcall*)(void* task, float* out_pair, float speed);
using RouteIsCompleteFn     = uint8_t  (__fastcall*)(void* task_plus_30);
using SliceFreeFn           = void     (__fastcall*)(void* slice);
using SlotReassignFn        = void     (__fastcall*)(void* group, void* form, void* slice, uint8_t full_flag);
using RouteProjectMemberFn  = void     (__fastcall*)(RouteCursor* cur, void* member, uint8_t is_comp);
using CursorCmpFn           = uint8_t  (__fastcall*)(const RouteCursor* a, const RouteCursor* b);
using ArenaClearFn          = void     (__fastcall*)(void* arena, uint32_t keep_count);
using GroupStopResetFn      = void     (__fastcall*)(void* group);
using GroupMemberStopFn     = void     (__fastcall*)(void* group, uint8_t param_2);

struct NativeApis {
    ResolveWorldPosFn    resolve_world_pos      = nullptr;
    GetGroupSpeedFn      get_group_speed        = nullptr;
    LookaheadRadiusFn    lookahead_radius       = nullptr;
    RouteIsCompleteFn    route_is_complete      = nullptr;
    SliceFreeFn          slice_free             = nullptr;
    SlotReassignFn       slot_reassign          = nullptr;
    RouteProjectMemberFn route_project_member   = nullptr;
    CursorCmpFn          cursor_cmp             = nullptr;
    const float*         heading_table          = nullptr;
    // Hook 6 (Shift ATTACK -> EXIT MOVE 7s)
    ArenaClearFn         arena_clear            = nullptr;
    GroupStopResetFn     group_stop_reset       = nullptr;
    GroupMemberStopFn    group_member_stop      = nullptr;
    const uint32_t*      global_tick_ms         = nullptr;
    uintptr_t            vtable_attack_order    = 0;
    uintptr_t            vtable_move_order      = 0;
    uintptr_t            vtable_melee_shorttask = 0;
};

static NativeApis g_api;

static CorridorSlotEngineFn g_orig_corridor_slot_engine = nullptr;
static GroupDispatchFn      g_orig_group_dispatch       = nullptr;
static TaskPre2Fn           g_orig_task_pre2            = nullptr;
static SegLookupFn          g_orig_seg_lookup           = nullptr;
static RouteEvalFn          g_orig_route_eval           = nullptr;
static OrderQueueTickerFn   g_orig_order_queue_ticker   = nullptr;

// ============================================================================
// 4. Generic x64 Detour Slot (6 hooks, 14-byte FF 25 abs JMP)
// ============================================================================
static constexpr size_t NUM_HOOKS = 6;
struct HookSlot {
    uint8_t* target      = nullptr;
    uint8_t* trampoline  = nullptr;
    size_t   stolen_len  = 0;
    uint8_t  orig_bytes[32] = {};
    void*    detour      = nullptr;
    bool     active      = false;
};

static HookSlot g_hooks[NUM_HOOKS];
static uint8_t* g_tramp_block = nullptr;

static void write_abs_jmp14(uint8_t* dst, uintptr_t target) {
    dst[0] = 0xFF; dst[1] = 0x25;
    dst[2] = 0x00; dst[3] = 0x00; dst[4] = 0x00; dst[5] = 0x00;
    std::memcpy(dst + 6, &target, sizeof(target));
}

// ============================================================================
// 5. Pure Logic Helpers
// ============================================================================
inline bool norm2(float x, float z, float& ox, float& oz) {
    float l = std::sqrt(x * x + z * z);
    if (!(l > 1e-4f)) return false;
    ox = x / l; oz = z / l;
    return true;
}

inline uint16_t vec_to_heading_u16(float fx, float fz) {
    float ang = std::atan2(fx, fz);
    if (ang < 0.0f) ang += 2.0f * PI_F;
    float scaled = ang * (65536.0f / (2.0f * PI_F));
    return static_cast<uint16_t>(static_cast<int32_t>(scaled) & 0xFFFF);
}

inline void heading_u16_to_vec(uint16_t h, const float* table, float& fx, float& fz) {
    if (table != nullptr) {
        float tx = table[static_cast<size_t>(h) * 2 + 0];
        float tz = table[static_cast<size_t>(h) * 2 + 1];
        if (tx * tx + tz * tz > 0.5f) {
            fx = tx; fz = tz;
            return;
        }
    }
    float ang = static_cast<float>(h) * (2.0f * PI_F / 65536.0f);
    fx = std::sin(ang);
    fz = std::cos(ang);
}

inline float seg_length_xz(const uint8_t* seg) {
    if (!seg) return 0.0f;
    float ex = *reinterpret_cast<const float*>(seg + SEG_OFF_EXIT_X);
    float ez = *reinterpret_cast<const float*>(seg + SEG_OFF_EXIT_Z);
    float sx = *reinterpret_cast<const float*>(seg + SEG_OFF_ENTRY_X);
    float sz = *reinterpret_cast<const float*>(seg + SEG_OFF_ENTRY_Z);
    return std::sqrt((ex - sx) * (ex - sx) + (ez - sz) * (ez - sz));
}

inline void advance_cursor_readonly(RouteCursor& cur, float dist) {
    if (!cur.seg) return;
    uint8_t* seg = reinterpret_cast<uint8_t*>(cur.seg);
    float ct = cur.t;
    if (ct < 0.0f) ct = 0.0f;
    if (ct > 1.0f) ct = 1.0f;
    float rem = (dist > 0.0f) ? dist : 0.0f;

    for (int hop = 0; hop < 64 && seg != nullptr && rem > 0.0f; ++hop) {
        float len = seg_length_xz(seg);
        float avail = (len > 1e-4f) ? ((1.0f - ct) * len) : 0.0f;
        if (rem < avail && len > 1e-4f) {
            ct += rem / len;
            if (ct > 1.0f) ct = 1.0f;
            rem = 0.0f;
            break;
        }
        rem -= avail;
        uint8_t* nxt = *reinterpret_cast<uint8_t* const*>(seg + SEG_OFF_NEXT);
        if (!nxt) {
            ct = 1.0f;
            rem = 0.0f;
            break;
        }
        seg = nxt;
        ct  = 0.0f;
    }

    if (cur.route != nullptr && seg != nullptr) {
        float rw = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(cur.route) + ROUTE_OFF_WIDTH_A8);
        if (rw > 1.0f) rw = 1.0f;
        for (int hop = 0; hop < 64 && seg != nullptr; ++hop) {
            float sw = *reinterpret_cast<const float*>(seg + SEG_OFF_WIDTH_BC);
            if (!(sw < rw)) break;
            uint8_t* nxt = *reinterpret_cast<uint8_t* const*>(seg + SEG_OFF_NEXT);
            if (!nxt) {
                if (ct < 1.0f) ct = 1.0f;
                break;
            }
            seg = nxt;
            ct  = 0.0f;
        }
    }

    cur.seg = seg;
    cur.t   = ct;
}

// Method 1 core: detect & skip zero-radius hinge wedges on sharp (> ~70 deg) bends directly onto next straight Quad
// while carrying forward traversed outer-arc progress smoothly (0.35x centerline speed) so the unit never freezes!
enum class WedgeSkipResult { NotWedge = 0, KeptGentle = 1, KeptSpecial = 2, Skipped = 3 };

inline WedgeSkipResult classify_wedge_seg(
    const uint8_t* seg, uint8_t** out_prev_q, uint8_t** out_next_q, float* out_prev_wedges_len
) {
    if (!seg) return WedgeSkipResult::NotWedge;
    int32_t stype = *reinterpret_cast<const int32_t*>(seg + SEG_OFF_TYPE);
    if (stype == 0) return WedgeSkipResult::NotWedge;

    float prev_w_len = 0.0f;
    uint8_t* prev_q = *reinterpret_cast<uint8_t* const*>(seg + SEG_OFF_PREV);
    for (int hop = 0; hop < 4 && prev_q != nullptr; ++hop) {
        if (*reinterpret_cast<const int32_t*>(prev_q + SEG_OFF_TYPE) == 0) break;
        prev_w_len += seg_length_xz(prev_q);
        prev_q = *reinterpret_cast<uint8_t* const*>(prev_q + SEG_OFF_PREV);
    }
    if (!prev_q || *reinterpret_cast<const int32_t*>(prev_q + SEG_OFF_TYPE) != 0) {
        return WedgeSkipResult::KeptGentle;
    }

    uint8_t* next_q = *reinterpret_cast<uint8_t* const*>(seg + SEG_OFF_NEXT);
    for (int hop = 0; hop < 4 && next_q != nullptr; ++hop) {
        if (*reinterpret_cast<const int32_t*>(next_q + SEG_OFF_TYPE) == 0) break;
        next_q = *reinterpret_cast<uint8_t* const*>(next_q + SEG_OFF_NEXT);
    }
    if (!next_q || *reinterpret_cast<const int32_t*>(next_q + SEG_OFF_TYPE) != 0) {
        return WedgeSkipResult::KeptGentle;
    }

    // Never skip wedges touching special navmesh segments (siege walls / bridges / gates)
    int32_t sp_p = *reinterpret_cast<const int32_t*>(prev_q + SEG_OFF_SP_INLINE_CNT)
                 + *reinterpret_cast<const int32_t*>(prev_q + SEG_OFF_SP_HEAP_CNT);
    int32_t sp_w = *reinterpret_cast<const int32_t*>(seg + SEG_OFF_SP_INLINE_CNT)
                 + *reinterpret_cast<const int32_t*>(seg + SEG_OFF_SP_HEAP_CNT);
    int32_t sp_n = *reinterpret_cast<const int32_t*>(next_q + SEG_OFF_SP_INLINE_CNT)
                 + *reinterpret_cast<const int32_t*>(next_q + SEG_OFF_SP_HEAP_CNT);
    if (sp_p != 0 || sp_w != 0 || sp_n != 0) {
        return WedgeSkipResult::KeptSpecial;
    }

    float pfx = 0.0f, pfz = 0.0f, nfx = 0.0f, nfz = 0.0f;
    if (!norm2(-*reinterpret_cast<const float*>(prev_q + SEG_OFF_BACK_X),
               -*reinterpret_cast<const float*>(prev_q + SEG_OFF_BACK_Z), pfx, pfz) ||
        !norm2(-*reinterpret_cast<const float*>(next_q + SEG_OFF_BACK_X),
               -*reinterpret_cast<const float*>(next_q + SEG_OFF_BACK_Z), nfx, nfz)) {
        return WedgeSkipResult::KeptGentle;
    }

    float dot = pfx * nfx + pfz * nfz;
    if (dot >= L1_WEDGE_SKIP_DOT_THRESH) {
        return WedgeSkipResult::KeptGentle; // <= ~70 deg gentle curve: keep native wedge wheeling!
    }

    if (out_prev_q) *out_prev_q = prev_q;
    if (out_next_q) *out_next_q = next_q;
    if (out_prev_wedges_len) *out_prev_wedges_len = prev_w_len;
    return WedgeSkipResult::Skipped;
}

inline bool is_sharp_wedge_seg(const void* seg_ptr) {
    return classify_wedge_seg(reinterpret_cast<const uint8_t*>(seg_ptr), nullptr, nullptr, nullptr)
        == WedgeSkipResult::Skipped;
}

inline WedgeSkipResult skip_sharp_wedge_inplace(RouteCursor& cur) {
    if (!cur.seg) return WedgeSkipResult::NotWedge;
    auto* seg = reinterpret_cast<const uint8_t*>(cur.seg);
    uint8_t* prev_q = nullptr;
    uint8_t* next_q = nullptr;
    float prev_w_len = 0.0f;
    WedgeSkipResult r = classify_wedge_seg(seg, &prev_q, &next_q, &prev_w_len);
    if (r != WedgeSkipResult::Skipped) return r;

    float ct = cur.t;
    if (ct < 0.0f) ct = 0.0f;
    if (ct > 1.0f) ct = 1.0f;
    float passed = prev_w_len + ct * seg_length_xz(seg);
    float carry_dist = passed * L1_WEDGE_CARRY_SCALE;
    if (carry_dist < 0.25f) carry_dist = 0.25f;

    cur.seg = next_q;
    cur.t   = 0.0f;
    advance_cursor_readonly(cur, carry_dist);
    return WedgeSkipResult::Skipped;
}

// Per-task sharp-bend tracker (128-entry ring, zero heap alloc)
struct TaskReassignEntry {
    void*    task;
    void*    route;
    void*    last_seg;
    float    last_fx;
    float    last_fz;
    bool     has_fwd;
    uint64_t stamp;
};
static constexpr size_t TASK_CACHE_CAP = 128;
static TaskReassignEntry g_task_cache[TASK_CACHE_CAP] = {};
static uint64_t g_task_stamp = 1;
static SRWLOCK  g_task_lock  = SRWLOCK_INIT;

static bool task_cache_should_skip(void* task, void* route, void* seg, float fx, float fz, bool has_fwd) {
    AcquireSRWLockShared(&g_task_lock);
    bool skip = false;
    for (size_t i = 0; i < TASK_CACHE_CAP; ++i) {
        if (g_task_cache[i].task == task && g_task_cache[i].route == route) {
            // Direction-aware dedup: safe even if allocator recycles a RouteSegment* with reversed heading!
            if (has_fwd && g_task_cache[i].has_fwd) {
                float d = g_task_cache[i].last_fx * fx + g_task_cache[i].last_fz * fz;
                if (d >= 0.85f) skip = true;
            } else if (g_task_cache[i].last_seg == seg) {
                skip = true;
            }
            break;
        }
    }
    ReleaseSRWLockShared(&g_task_lock);
    return skip;
}

static void task_cache_mark(void* task, void* route, void* seg, float fx, float fz, bool has_fwd) {
    AcquireSRWLockExclusive(&g_task_lock);
    size_t free_idx = TASK_CACHE_CAP;
    size_t oldest_idx = 0;
    uint64_t oldest_stamp = UINT64_MAX;
    for (size_t i = 0; i < TASK_CACHE_CAP; ++i) {
        if (g_task_cache[i].task == task && g_task_cache[i].route == route) {
            g_task_cache[i].last_seg = seg;
            g_task_cache[i].last_fx  = fx;
            g_task_cache[i].last_fz  = fz;
            g_task_cache[i].has_fwd  = has_fwd;
            g_task_cache[i].stamp    = ++g_task_stamp;
            ReleaseSRWLockExclusive(&g_task_lock);
            return;
        }
        if (g_task_cache[i].task == nullptr && free_idx == TASK_CACHE_CAP) free_idx = i;
        if (g_task_cache[i].stamp < oldest_stamp) {
            oldest_stamp = g_task_cache[i].stamp;
            oldest_idx = i;
        }
    }
    size_t idx = (free_idx < TASK_CACHE_CAP) ? free_idx : oldest_idx;
    g_task_cache[idx] = { task, route, seg, fx, fz, has_fwd, ++g_task_stamp };
    ReleaseSRWLockExclusive(&g_task_lock);
}

static void task_cache_clear() {
    AcquireSRWLockExclusive(&g_task_lock);
    std::memset(g_task_cache, 0, sizeof(g_task_cache));
    g_task_stamp = 1;
    ReleaseSRWLockExclusive(&g_task_lock);
}

enum class Stage1Decision {
    KeepNormal = 0,
    KeepSpecialNavmesh = 1,
    SkipSharpTurn = 2,
    SkipBackwardSlot = 3,
};

inline Stage1Decision evaluate_stage1_gate(
    int32_t seg_m_special_cnt, int32_t seg_t_special_cnt,
    float seg_m_tan_x, float seg_m_tan_z,
    float seg_t_tan_x, float seg_t_tan_z,
    float member_x, float member_z,
    float target_x, float target_z
) {
    if (seg_m_special_cnt != 0 || seg_t_special_cnt != 0) return Stage1Decision::KeepSpecialNavmesh;
    float nmx, nmz, ntx, ntz;
    if (!norm2(-seg_m_tan_z, seg_m_tan_x, nmx, nmz)) return Stage1Decision::KeepNormal;
    if (!norm2(-seg_t_tan_z, seg_t_tan_x, ntx, ntz)) return Stage1Decision::KeepNormal;

    if (nmx * ntx + nmz * ntz < L4_SHARP_DOT_THRESH) return Stage1Decision::SkipSharpTurn;
    if (nmx * (target_x - member_x) + nmz * (target_z - member_z) < L4_BACKWARD_SLOT_MARGIN) {
        return Stage1Decision::SkipBackwardSlot;
    }
    return Stage1Decision::KeepNormal;
}

// Airborne / flying unit conservative guard (UnitRoot + 0x154 != 0)
static thread_local bool  tl_airborne_dispatch = false;
// Set by Hook 2 when a sharp turn is still > L2_CORNER_COMMIT_DIST_M ahead so Hook 5 holds
// lookahead at the corner exit (t=1.0) instead of prematurely turning or stalling!
static thread_local void* tl_hold_corner_seg   = nullptr;

inline bool is_unit_root_airborne(const void* root) {
    if (!root) return false;
    return *reinterpret_cast<const int32_t*>(
        reinterpret_cast<const uint8_t*>(root) + ROOT_OFF_AIRBORNE_STATE) != 0;
}

inline bool is_group_airborne(const void* group) {
    if (!group) return false;
    const void* root = *reinterpret_cast<void* const*>(
        reinterpret_cast<const uint8_t*>(group) + GROUP_OFF_UNIT_ROOT);
    return is_unit_root_airborne(root);
}

inline bool is_route_airborne(const void* route) {
    if (!route) return false;
    const void* root = *reinterpret_cast<void* const*>(
        reinterpret_cast<const uint8_t*>(route) + ROUTE_OFF_UNIT_ROOT);
    return is_unit_root_airborne(root);
}

// Unified sharp-turn lookahead scanner shared by Hook 2 (corner commit), Hook 3 (hairpin jump guard),
// and Hook 5 (route_eval hold-at-corner).
// Scans forward from base.seg toward target_seg (up to 32 hops):
//   - If base.seg itself is a sharp wedge, returns true with rem=0 and next_q = next straight Quad.
//   - If a sharp (> ~70 deg) wedge OR direct sharp Quad->Quad (non-special navmesh) lies at/before target_seg,
//     returns true with rem_before_sharp, last_pre_q (straight Quad right before corner), and next_q (straight Quad after corner).
inline bool find_sharp_turn_ahead(
    const RouteCursor& base, const void* target_seg,
    float* out_rem_m, void** out_last_pre_q, void** out_next_q
) {
    if (out_rem_m)      *out_rem_m      = 0.0f;
    if (out_last_pre_q) *out_last_pre_q = base.seg;
    if (out_next_q)     *out_next_q     = nullptr;
    if (!base.seg) return false;

    const auto* bseg = reinterpret_cast<const uint8_t*>(base.seg);
    int32_t btype = *reinterpret_cast<const int32_t*>(bseg + SEG_OFF_TYPE);
    if (btype != 0) {
        uint8_t* nq = nullptr;
        if (classify_wedge_seg(bseg, nullptr, &nq, nullptr) == WedgeSkipResult::Skipped && nq != nullptr) {
            if (out_rem_m)      *out_rem_m      = 0.0f;
            if (out_last_pre_q) *out_last_pre_q = base.seg;
            if (out_next_q)     *out_next_q     = nq;
            return true;
        }
        return false;
    }

    if (!target_seg || base.seg == target_seg) return false;

    float bfx = 0.0f, bfz = 0.0f;
    if (!norm2(-*reinterpret_cast<const float*>(bseg + SEG_OFF_BACK_X),
               -*reinterpret_cast<const float*>(bseg + SEG_OFF_BACK_Z), bfx, bfz)) {
        return false;
    }

    float bt = base.t;
    if (bt < 0.0f) bt = 0.0f;
    if (bt > 1.0f) bt = 1.0f;
    float rem_before_sharp = (1.0f - bt) * seg_length_xz(bseg);
    const uint8_t* last_pre_q = bseg;

    const uint8_t* cur = *reinterpret_cast<uint8_t* const*>(bseg + SEG_OFF_NEXT);
    for (int hop = 0; hop < 32 && cur != nullptr; ++hop) {
        int32_t ctype = *reinterpret_cast<const int32_t*>(cur + SEG_OFF_TYPE);
        if (ctype != 0) {
            uint8_t* nq = nullptr;
            if (classify_wedge_seg(cur, nullptr, &nq, nullptr) == WedgeSkipResult::Skipped && nq != nullptr) {
                if (out_rem_m)      *out_rem_m      = rem_before_sharp;
                if (out_last_pre_q) *out_last_pre_q = const_cast<uint8_t*>(last_pre_q);
                if (out_next_q)     *out_next_q     = nq;
                return true;
            }
        } else {
            float cfx = 0.0f, cfz = 0.0f;
            if (norm2(-*reinterpret_cast<const float*>(cur + SEG_OFF_BACK_X),
                      -*reinterpret_cast<const float*>(cur + SEG_OFF_BACK_Z), cfx, cfz)) {
                if (bfx * cfx + bfz * cfz < L1_WEDGE_SKIP_DOT_THRESH) {
                    int32_t sp_prev = *reinterpret_cast<const int32_t*>(last_pre_q + SEG_OFF_SP_INLINE_CNT)
                                    + *reinterpret_cast<const int32_t*>(last_pre_q + SEG_OFF_SP_HEAP_CNT);
                    int32_t sp_cur  = *reinterpret_cast<const int32_t*>(cur + SEG_OFF_SP_INLINE_CNT)
                                    + *reinterpret_cast<const int32_t*>(cur + SEG_OFF_SP_HEAP_CNT);
                    if (sp_prev == 0 && sp_cur == 0) {
                        if (out_rem_m)      *out_rem_m      = rem_before_sharp;
                        if (out_last_pre_q) *out_last_pre_q = const_cast<uint8_t*>(last_pre_q);
                        if (out_next_q)     *out_next_q     = const_cast<uint8_t*>(cur);
                        return true;
                    }
                    return false;
                }
            }
            last_pre_q = cur;
        }
        if (cur == reinterpret_cast<const uint8_t*>(target_seg)) {
            return false; // Reached target_seg with zero sharp turns (straight/collinear/gentle <= 45 deg)
        }
        rem_before_sharp += seg_length_xz(cur);
        cur = *reinterpret_cast<uint8_t* const*>(cur + SEG_OFF_NEXT);
    }
    return false;
}

inline bool is_premature_sharp_jump(const RouteCursor& base, const RouteCursor& cand) {
    if (!base.seg || !cand.seg || base.seg == cand.seg) return false;
    const auto* bseg = reinterpret_cast<const uint8_t*>(base.seg);
    if (*reinterpret_cast<const int32_t*>(bseg + SEG_OFF_TYPE) != 0) return false;
    float rem = 0.0f;
    if (find_sharp_turn_ahead(base, cand.seg, &rem, nullptr, nullptr)) {
        return rem > L2_CORNER_COMMIT_DIST_M;
    }
    return false;
}

inline RouteCursor project_member_clamped_to_base_seg(const RouteCursor& base, const void* member) {
    RouteCursor out = base;
    if (!base.seg || !member) return out;
    const auto* bseg = reinterpret_cast<const uint8_t*>(base.seg);
    const auto* mb   = reinterpret_cast<const uint8_t*>(member);
    float mx = *reinterpret_cast<const float*>(mb + MEMBER_OFF_POS_X);
    float mz = *reinterpret_cast<const float*>(mb + MEMBER_OFF_POS_Z);
    if (!std::isfinite(mx) || !std::isfinite(mz)) return out;

    float bfx = 0.0f, bfz = 0.0f;
    bool b_ok = norm2(-*reinterpret_cast<const float*>(bseg + SEG_OFF_BACK_X),
                      -*reinterpret_cast<const float*>(bseg + SEG_OFF_BACK_Z), bfx, bfz);

    // Walk along the pre-corner straight/gentle run (never crossing a sharp wedge or > ~70 deg bend)
    // and pick the closest segment among pre-corner segments so collinear splits never stall at t=1.0!
    const uint8_t* best_seg = bseg;
    float best_t = base.t;
    float best_d2 = 1e30f;

    const uint8_t* cur = bseg;
    for (int hop = 0; hop < 8 && cur != nullptr; ++hop) {
        if (hop > 0) {
            int32_t ctype = *reinterpret_cast<const int32_t*>(cur + SEG_OFF_TYPE);
            if (ctype != 0) break; // stop before any wedge
            float cfx = 0.0f, cfz = 0.0f;
            if (b_ok && norm2(-*reinterpret_cast<const float*>(cur + SEG_OFF_BACK_X),
                              -*reinterpret_cast<const float*>(cur + SEG_OFF_BACK_Z), cfx, cfz)) {
                if (bfx * cfx + bfz * cfz < L1_WEDGE_SKIP_DOT_THRESH) break; // stop before sharp Quad->Quad bend
            }
        }
        float sx = *reinterpret_cast<const float*>(cur + SEG_OFF_ENTRY_X);
        float sz = *reinterpret_cast<const float*>(cur + SEG_OFF_ENTRY_Z);
        float ex = *reinterpret_cast<const float*>(cur + SEG_OFF_EXIT_X);
        float ez = *reinterpret_cast<const float*>(cur + SEG_OFF_EXIT_Z);
        float dx = ex - sx;
        float dz = ez - sz;
        float l2 = dx * dx + dz * dz;
        float pt = (l2 > 1e-4f) ? (((mx - sx) * dx + (mz - sz) * dz) / l2) : 0.0f;
        if (pt < 0.0f) pt = 0.0f;
        if (pt > 1.0f) pt = 1.0f;
        float px = sx + dx * pt;
        float pz = sz + dz * pt;
        float d2 = (mx - px) * (mx - px) + (mz - pz) * (mz - pz);
        if (d2 < best_d2) {
            best_d2  = d2;
            best_seg = cur;
            best_t   = pt;
        }
        cur = *reinterpret_cast<uint8_t* const*>(cur + SEG_OFF_NEXT);
    }

    if (best_seg == bseg) {
        if (best_t > out.t) out.t = best_t;
    } else {
        out.seg = const_cast<uint8_t*>(best_seg);
        out.t   = best_t;
    }
    return out;
}

// ============================================================================
// 6. Hook 5 (Method 1): Sharp Wedge Skip inside route_eval (0x142F4B56C)
// ============================================================================
static void* __fastcall hooked_route_eval(void* route, RouteCursor* cur) {
    g_stats.l1_route_eval_calls.fetch_add(1, std::memory_order_relaxed);
    if (g_enabled.load(std::memory_order_acquire) && g_en_l1_wedge_skip.load(std::memory_order_acquire) &&
        !tl_airborne_dispatch && route != nullptr && cur != nullptr && cur->seg != nullptr) {
        if (is_route_airborne(route)) {
            g_stats.airborne_skips.fetch_add(1, std::memory_order_relaxed);
            return g_orig_route_eval(route, cur);
        }
        if (tl_hold_corner_seg != nullptr) {
            cur->seg = tl_hold_corner_seg;
            cur->t   = 1.0f;
            return g_orig_route_eval(route, cur);
        }
        WedgeSkipResult r = skip_sharp_wedge_inplace(*cur);
        if (r == WedgeSkipResult::Skipped) {
            g_stats.l1_wedge_skips.fetch_add(1, std::memory_order_relaxed);
        } else if (r == WedgeSkipResult::KeptGentle) {
            g_stats.l1_wedge_kept_gentle.fetch_add(1, std::memory_order_relaxed);
        } else if (r == WedgeSkipResult::KeptSpecial) {
            g_stats.l1_wedge_kept_special.fetch_add(1, std::memory_order_relaxed);
        }
    }
    return g_orig_route_eval(route, cur);
}

// ============================================================================
// 7. Hook 1: Layer 3 Corridor Anti-Fold + Unclamped Wall-Safe Continuation
// ============================================================================
static int emit_parallel_continuation(void* slice, void* last_placer, int rem, void** builder, uint64_t* out_ranks) {
    if (rem <= 0 || !last_placer || !builder) return rem;
    using BuilderEmitFn = int (__fastcall*)(void** builder, RankEmitDesc* desc);

    auto* lp = reinterpret_cast<uint8_t*>(last_placer);
    auto* bb = reinterpret_cast<uint8_t*>(builder);
    float row_sp  = *reinterpret_cast<const float*>(bb + 0x14);
    float rem_off = *reinterpret_cast<const float*>(bb + 0x18);
    int32_t cur_rank_idx = *reinterpret_cast<const int32_t*>(bb + 0x1C);
    if (rem_off < 0.0f || rem_off > row_sp * 2.0f) rem_off = 0.0f;
    // Guard against CA's quad_placer_38 exact rem_off==0 edge case when anchor lands on entry_pt (or k*row_sp)
    if (cur_rank_idx > 0 && rem_off < 1e-3f) {
        rem_off = row_sp;
    }

    float bx = *reinterpret_cast<const float*>(lp + PLACER_OFF_BACK_X);
    float bz = *reinterpret_cast<const float*>(lp + PLACER_OFF_BACK_Z);
    float nbx = 0.0f, nbz = 0.0f;

    int32_t pl_type = *reinterpret_cast<const int32_t*>(lp + PLACER_OFF_TYPE);
    float w_base = (pl_type == 0)
        ? *reinterpret_cast<const float*>(lp + PLACER_OFF_WIDTH_QUAD)
        : *reinterpret_cast<const float*>(lp + PLACER_OFF_WIDTH_WEDGE);
    float w_margin = *reinterpret_cast<const float*>(lp + PLACER_OFF_MARGIN);
    float w_max    = *reinterpret_cast<const float*>(lp + PLACER_OFF_MAX_WIDTH);
    float width    = (w_base <= w_max) ? w_base : w_max;
    float w_min    = w_base - w_margin;
    if (width < w_min) width = w_min;

    if (!norm2(bx, bz, nbx, nbz) || !(row_sp >= 0.1f && row_sp <= 25.0f) || !(width >= 0.5f && width <= 250.0f)) {
        return rem;
    }

    float ex = *reinterpret_cast<const float*>(lp + PLACER_OFF_ENTRY_X);
    float ez = *reinterpret_cast<const float*>(lp + PLACER_OFF_ENTRY_Z);
    float cx = ex + nbx * rem_off;
    float cz = ez + nbz * rem_off;

    float rx = 0.0f, rz = 0.0f;
    uint16_t hdg = 0;
    if (pl_type == 0) {
        rx  = *reinterpret_cast<const float*>(lp + PLACER_OFF_RIGHT_X);
        rz  = *reinterpret_cast<const float*>(lp + PLACER_OFF_RIGHT_Z);
        hdg = *reinterpret_cast<const uint16_t*>(lp + PLACER_OFF_HEADING_U16);
        if (rx * rx + rz * rz < 0.25f) { rx = -nbz; rz = nbx; }
    } else {
        rx  = -nbz;
        rz  =  nbx;
        hdg = vec_to_heading_u16(-nbx, -nbz);
    }

    void** b_vt = *reinterpret_cast<void***>(builder);
    auto fn_emit = reinterpret_cast<BuilderEmitFn>(b_vt[0]);

    // Zero polygon clamp counts (+0x58, +0x64) on stack-local seg_geom copy so 0x142F6A15C
    // snaps each extrapolated rank directly to its true unclamped (cx, cz) on the live navmesh.
    uint8_t unclamped_geom[0x78];
    std::memcpy(unclamped_geom, lp + PLACER_OFF_SEG_GEOM, sizeof(unclamped_geom));
    *reinterpret_cast<uint32_t*>(unclamped_geom + 0x58) = 0;
    *reinterpret_cast<int32_t*>(unclamped_geom + 0x64)  = 0;

    uint64_t ranks = 0;
    for (int r = 0; r < L3_MAX_EXTRAP_RANKS && rem > 0; ++r) {
        RankEmitDesc desc = {};
        desc.slice        = slice;
        desc.flag_90      = 0;
        desc.seg_geom     = unclamped_geom;
        desc.center_x     = cx;
        desc.center_z     = cz;
        desc.right_x      = rx;
        desc.right_z      = rz;
        desc.width        = width;
        desc.heading_u16  = hdg;
        desc.rem_soldiers = rem;

        int new_rem = fn_emit(builder, &desc);
        *reinterpret_cast<int32_t*>(bb + 0x1C) += 1;
        ++ranks;
        if (new_rem >= rem || new_rem < 0) break;
        rem = new_rem;
        cx += nbx * row_sp;
        cz += nbz * row_sp;
    }
    if (out_ranks) *out_ranks = ranks;
    return rem;
}

static void __fastcall hooked_corridor_slot_engine(void* slice, int rem, void** builder) {
    g_stats.l3_calls.fetch_add(1, std::memory_order_relaxed);
    if (!g_enabled.load(std::memory_order_acquire) || !g_en_l3.load(std::memory_order_acquire) ||
        tl_airborne_dispatch || !slice || !builder || rem < 4 || !g_api.resolve_world_pos) {
        g_orig_corridor_slot_engine(slice, rem, builder);
        return;
    }

    auto* slice_b = reinterpret_cast<uint8_t*>(slice);
    uint32_t cnt  = *reinterpret_cast<const uint32_t*>(slice_b + 0x0C);
    void**   arr  = *reinterpret_cast<void***>(slice_b + 0x10);
    if (cnt == 0 || !arr || !arr[0]) {
        g_orig_corridor_slot_engine(slice, rem, builder);
        return;
    }

    using PlacerFirstFn = int (__fastcall*)(void* placer, void* slice, float* anchor_xz, int rem, void** builder);
    using PlacerNextFn  = int (__fastcall*)(void* placer, void* slice, int rem, void** builder);
    using BuilderFallFn = void (__fastcall*)(void** builder);

    float head_bx = 0.0f, head_bz = 0.0f;
    bool  head_dir_ok = false;
    void* last_placer = nullptr;
    auto* bb = reinterpret_cast<uint8_t*>(builder);

    for (uint32_t i = 0; i < cnt && rem > 0; ++i) {
        void* pl = arr[i];
        if (!pl) break;
        auto* pl_b = reinterpret_cast<uint8_t*>(pl);
        float bx = *reinterpret_cast<const float*>(pl_b + PLACER_OFF_BACK_X);
        float bz = *reinterpret_cast<const float*>(pl_b + PLACER_OFF_BACK_Z);
        float nbx = 0.0f, nbz = 0.0f;
        bool dir_ok = norm2(bx, bz, nbx, nbz);

        void** pl_vt = *reinterpret_cast<void***>(pl);
        if (i == 0) {
            head_bx = nbx; head_bz = nbz; head_dir_ok = dir_ok;
            float pos4[4] = {0, 0, 0, 0};
            float* p = g_api.resolve_world_pos(slice_b + 0x18, pos4);
            float anchor[2] = { p[0], p[2] };
            auto fn_first = reinterpret_cast<PlacerFirstFn>(pl_vt[0x38 / 8]);
            rem = fn_first(pl, slice, anchor, rem, builder);
            last_placer = pl;
        } else {
            // Only cut backtracking when last_placer is a straight Quad (type == 0) so we never extrapolate
            // from a WedgePlacer's outer-arc point, and never touch gentle 0..45 deg curves!
            bool last_is_quad = (last_placer != nullptr) &&
                (*reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(last_placer) + PLACER_OFF_TYPE) == 0);
            if (last_is_quad && head_dir_ok) {
                float eff_dot = dir_ok ? (head_bx * nbx + head_bz * nbz) : 1.0f;
                int32_t pl_type = *reinterpret_cast<const int32_t*>(pl_b + PLACER_OFF_TYPE);
                // If backtracking into a WedgePlacer, look through up to 4 placers to the enclosing prev QuadPlacer!
                if (pl_type != 0) {
                    for (uint32_t j = i + 1; j < cnt && j <= i + 4; ++j) {
                        if (!arr[j]) break;
                        auto* q_b = reinterpret_cast<const uint8_t*>(arr[j]);
                        if (*reinterpret_cast<const int32_t*>(q_b + PLACER_OFF_TYPE) == 0) {
                            float qbx = 0.0f, qbz = 0.0f;
                            if (norm2(*reinterpret_cast<const float*>(q_b + PLACER_OFF_BACK_X),
                                      *reinterpret_cast<const float*>(q_b + PLACER_OFF_BACK_Z), qbx, qbz)) {
                                float qdot = head_bx * qbx + head_bz * qbz;
                                if (qdot < eff_dot) eff_dot = qdot;
                            }
                            break;
                        }
                    }
                }
                if (eff_dot < L3_HAIRPIN_FORCE_THRESH) {
                    g_stats.l3_fold_cuts.fetch_add(1, std::memory_order_relaxed);
                    break;
                }
                if (eff_dot < L3_ANTIFOLD_DOT_THRESH) {
                    auto* sv = *reinterpret_cast<uint8_t**>(bb + 0x28);
                    uint32_t saved_scnt = sv ? *reinterpret_cast<const uint32_t*>(sv + 0x0C) : 0u;
                    int32_t  saved_ridx = *reinterpret_cast<const int32_t*>(bb + 0x1C);
                    float    saved_roff = *reinterpret_cast<const float*>(bb + 0x18);
                    int      saved_rem  = rem;
                    uint64_t ranks_added = 0;

                    int new_rem = emit_parallel_continuation(slice, last_placer, rem, builder, &ranks_added);

                    bool hit_wall = false;
                    if (sv != nullptr) {
                        uint32_t now_scnt = *reinterpret_cast<const uint32_t*>(sv + 0x0C);
                        auto*    sdata    = *reinterpret_cast<const uint8_t* const*>(sv + 0x10);
                        if (now_scnt > saved_scnt && sdata != nullptr) {
                            uint32_t added = now_scnt - saved_scnt;
                            uint32_t bad   = 0;
                            for (uint32_t k = saved_scnt; k < now_scnt; ++k) {
                                if (sdata[static_cast<size_t>(k) * 0x30 + 0x20] == 0) ++bad;
                            }
                            if (bad * 4u > added) hit_wall = true;
                        }
                    }

                    if (hit_wall) {
                        *reinterpret_cast<uint32_t*>(sv + 0x0C) = saved_scnt;
                        *reinterpret_cast<int32_t*>(bb + 0x1C)  = saved_ridx;
                        *reinterpret_cast<float*>(bb + 0x18)    = saved_roff;
                        rem = saved_rem;
                        g_stats.l3_wall_rollbacks.fetch_add(1, std::memory_order_relaxed);
                    } else {
                        rem = new_rem;
                        g_stats.l3_fold_cuts.fetch_add(1, std::memory_order_relaxed);
                        g_stats.l3_extrap_ranks.fetch_add(ranks_added, std::memory_order_relaxed);
                        break;
                    }
                }
            }
            auto fn_next = reinterpret_cast<PlacerNextFn>(pl_vt[0x30 / 8]);
            rem = fn_next(pl, slice, rem, builder);
            last_placer = pl;
        }
        arr = *reinterpret_cast<void***>(slice_b + 0x10);
    }

    if (rem > 0 && last_placer != nullptr &&
        *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(last_placer) + PLACER_OFF_TYPE) == 0) {
        uint64_t ranks_added = 0;
        rem = emit_parallel_continuation(slice, last_placer, rem, builder, &ranks_added);
        g_stats.l3_extrap_ranks.fetch_add(ranks_added, std::memory_order_relaxed);
    }

    if (rem > 0) {
        void** b_vt = *reinterpret_cast<void***>(builder);
        auto fn_fall = reinterpret_cast<BuilderFallFn>(b_vt[0x20 / 8]);
        for (; rem > 0; --rem) {
            fn_fall(builder);
            g_stats.l3_fallback_legacy.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

// ============================================================================
// 8. Hook 2: Sharp-Bend Native Full Uncrossing (0x14328F664)
// ============================================================================
static thread_local bool tl_in_dispatch = false;
static SRWLOCK g_reassign_lock = SRWLOCK_INIT;

static void __fastcall hooked_group_dispatch(void* task, uint8_t force_flag) {
    g_stats.l2_dispatch_calls.fetch_add(1, std::memory_order_relaxed);
    if (!g_enabled.load(std::memory_order_acquire) || !g_en_l2_reassign.load(std::memory_order_acquire) ||
        tl_in_dispatch || !task ||
        !g_api.get_group_speed || !g_api.lookahead_radius ||
        !g_orig_route_eval || !g_api.slice_free || !g_api.slot_reassign) {
        g_orig_group_dispatch(task, force_flag);
        return;
    }

    tl_in_dispatch = true;

    auto* tb     = reinterpret_cast<uint8_t*>(task);
    void* group  = *reinterpret_cast<void**>(tb + TASK_OFF_GROUP);
    void* route  = *reinterpret_cast<void**>(tb + TASK_OFF_ROUTE);
    uint8_t endf = *reinterpret_cast<const uint8_t*>(tb + TASK_OFF_AT_END);

    // Conservative airborne guard: leave flying units (UnitRoot + 0x154 != 0) 100% vanilla across Hooks 1/2/4/5
    if (is_group_airborne(group)) {
        g_stats.airborne_skips.fetch_add(1, std::memory_order_relaxed);
        bool prev_air = tl_airborne_dispatch;
        tl_airborne_dispatch = true;
        g_orig_group_dispatch(task, force_flag);
        tl_airborne_dispatch = prev_air;
        tl_in_dispatch = false;
        return;
    }

    RouteCursor base_cur;
    std::memcpy(&base_cur, tb + TASK_OFF_CURSOR, sizeof(RouteCursor));

    void* prev_hold = tl_hold_corner_seg;
    tl_hold_corner_seg = nullptr;

    if (group && route && base_cur.seg && endf == 0) {
        auto* gb     = reinterpret_cast<uint8_t*>(group);
        uint32_t n   = *reinterpret_cast<const uint32_t*>(gb + GROUP_OFF_COUNT);
        void** mems  = *reinterpret_cast<void***>(gb + GROUP_OFF_MEMBERS);
        void*  form  = *reinterpret_cast<void**>(gb + GROUP_OFF_FORMATION);

        if (n >= 4 && n < 300 && mems && form) {
            uint32_t move_mode = *reinterpret_cast<const uint32_t*>(tb + TASK_OFF_MOVE_MODE);
            float spd = g_api.get_group_speed(group, move_mode, 0);
            float la_pair[2] = {0.0f, 0.0f};
            g_api.lookahead_radius(task, la_pair, spd);

            RouteCursor la_cur = base_cur;
            advance_cursor_readonly(la_cur, la_pair[0]);

            // Unified v4.1 Corner-Commit State Machine (eliminates corner stall & officer m[0] freeze!):
            //   - While > L2_CORNER_COMMIT_DIST_M (12m) before a >70-deg bend, hold lookahead at corner exit
            //     so the unit charges full speed up to the waypoint instead of cutting early or stalling.
            //   - Once <= 12m from the corner, IMMEDIATELY advance task->cursor onto (next_q, 0.0f) and
            //     evaluate slot_reassign(param_2=1) at advance((next_q, 0.0f), la_pair[0]) so the entire
            //     unit immediately reverses rank order AND moves straight down Leg 2 with ZERO corner pause!
            bool hold_pre_corner = false;
            float rem_to_sharp = 0.0f;
            void* last_pre_q   = nullptr;
            void* next_q       = nullptr;
            bool sharp_ahead = g_en_l1_wedge_skip.load(std::memory_order_acquire) &&
                find_sharp_turn_ahead(base_cur, la_cur.seg, &rem_to_sharp, &last_pre_q, &next_q);

            if (sharp_ahead && next_q != nullptr) {
                if (rem_to_sharp > L2_CORNER_COMMIT_DIST_M) {
                    tl_hold_corner_seg = last_pre_q;
                    hold_pre_corner = true;
                } else {
                    // Commit turn onto next_q! Advance task->cursor directly past the skipped wedge
                    RouteCursor committed_base = { route, next_q, 0.0f, 0 };
                    std::memcpy(tb + TASK_OFF_CURSOR, &committed_base, sizeof(RouteCursor));
                    la_cur = committed_base;
                    advance_cursor_readonly(la_cur, la_pair[0]);
                    // If a SECOND sharp corner lies > 12m ahead on next_q, hold lookahead at that next corner
                    float rem2 = 0.0f; void* pre_q2 = nullptr; void* next_q2 = nullptr;
                    if (find_sharp_turn_ahead(committed_base, la_cur.seg, &rem2, &pre_q2, &next_q2) &&
                        rem2 > L2_CORNER_COMMIT_DIST_M && pre_q2 != nullptr) {
                        tl_hold_corner_seg = pre_q2;
                        la_cur.seg = pre_q2;
                        la_cur.t   = 1.0f;
                    } else {
                        skip_sharp_wedge_inplace(la_cur);
                    }
                    g_stats.l1_wedge_skips.fetch_add(1, std::memory_order_relaxed);
                }
            } else if (g_en_l1_wedge_skip.load(std::memory_order_acquire)) {
                skip_sharp_wedge_inplace(la_cur);
            }

            if (!hold_pre_corner && la_cur.seg != nullptr) {
                auto* ls = reinterpret_cast<const uint8_t*>(la_cur.seg);
                float lfx = 0.0f, lfz = 0.0f;
                bool l_ok = norm2(-*reinterpret_cast<const float*>(ls + SEG_OFF_BACK_X),
                                  -*reinterpret_cast<const float*>(ls + SEG_OFF_BACK_Z), lfx, lfz);

                if (l_ok && !task_cache_should_skip(task, route, la_cur.seg, lfx, lfz, l_ok)) {
                    auto* bs = reinterpret_cast<const uint8_t*>(base_cur.seg);
                    int32_t sp_cnt = *reinterpret_cast<const int32_t*>(ls + SEG_OFF_SP_INLINE_CNT)
                                   + *reinterpret_cast<const int32_t*>(ls + SEG_OFF_SP_HEAP_CNT);
                    if (sp_cnt != 0) {
                        g_stats.l2_reassign_skip_special.fetch_add(1, std::memory_order_relaxed);
                    } else {
                        float bfx = 0.0f, bfz = 0.0f;
                        bool b_ok = norm2(-*reinterpret_cast<const float*>(bs + SEG_OFF_BACK_X),
                                          -*reinterpret_cast<const float*>(bs + SEG_OFF_BACK_Z), bfx, bfz);
                        float dot_bs = b_ok ? (bfx * lfx + bfz * lfz) : 1.0f;

                        float sum_hx = 0.0f, sum_hz = 0.0f;
                        uint32_t step = (n > 32) ? (n / 32) : 1;
                        uint32_t scnt = 0;
                        for (uint32_t i = 0; i < n && scnt < 32; i += step) {
                            if (!mems[i]) continue;
                            auto* mb = reinterpret_cast<const uint8_t*>(mems[i]);
                            if (*reinterpret_cast<const uint8_t*>(mb + MEMBER_OFF_DETACHED) != 0) continue;
                            uint16_t hu = *reinterpret_cast<const uint16_t*>(mb + MEMBER_OFF_HEADING_U16);
                            float hx = 0.0f, hz = 0.0f;
                            heading_u16_to_vec(hu, g_api.heading_table, hx, hz);
                            sum_hx += hx; sum_hz += hz;
                            ++scnt;
                        }
                        float dot_uh = 1.0f;
                        if (scnt > 0) {
                            float uhx = sum_hx / static_cast<float>(scnt);
                            float uhz = sum_hz / static_cast<float>(scnt);
                            float ulen = std::sqrt(uhx * uhx + uhz * uhz);
                            if (ulen > 0.25f) dot_uh = (uhx / ulen) * lfx + (uhz / ulen) * lfz;
                        }

                        if (dot_uh < L2_REASSIGN_DOT_THRESH || dot_bs < L2_REASSIGN_DOT_THRESH) {
                            AcquireSRWLockExclusive(&g_reassign_lock);
                            void* slice = g_orig_route_eval(route, &la_cur);
                            if (slice != nullptr) {
                                g_api.slot_reassign(group, form, slice, 1);
                                g_api.slice_free(slice);
                                task_cache_mark(task, route, la_cur.seg, lfx, lfz, l_ok);
                                g_stats.l2_reassign_triggers.fetch_add(1, std::memory_order_relaxed);
                                force_flag = 1;
                            }
                            ReleaseSRWLockExclusive(&g_reassign_lock);
                        } else if (force_flag != 0) {
                            task_cache_mark(task, route, la_cur.seg, lfx, lfz, l_ok);
                        }
                    }
                }
            }
        }
    }

    g_orig_group_dispatch(task, force_flag);
    tl_hold_corner_seg = prev_hold;
    tl_in_dispatch = false;
}

// ============================================================================
// 9. Hook 3: Layer 2 Front-Rank Active Median Cursor (0x1432745F4)
// ============================================================================
static thread_local bool tl_in_pre2 = false;

static void __fastcall hooked_task_pre2(void* task) {
    g_stats.l2_pre2_calls.fetch_add(1, std::memory_order_relaxed);
    if (!g_enabled.load(std::memory_order_acquire) || !g_en_l2_cursor.load(std::memory_order_acquire) ||
        tl_in_pre2 || !task ||
        !g_api.route_is_complete || !g_api.route_project_member || !g_api.cursor_cmp) {
        g_orig_task_pre2(task);
        return;
    }

    tl_in_pre2 = true;

    auto* tb     = reinterpret_cast<uint8_t*>(task);
    void* group  = *reinterpret_cast<void**>(tb + TASK_OFF_GROUP);
    void* route  = *reinterpret_cast<void**>(tb + TASK_OFF_ROUTE);
    auto* cur_p  = reinterpret_cast<RouteCursor*>(tb + TASK_OFF_CURSOR);

    if (is_group_airborne(group)) {
        g_stats.airborne_skips.fetch_add(1, std::memory_order_relaxed);
        g_orig_task_pre2(task);
        tl_in_pre2 = false;
        return;
    }

    if (group && route && cur_p->route && cur_p->seg) {
        auto* gb    = reinterpret_cast<uint8_t*>(group);
        uint32_t n  = *reinterpret_cast<const uint32_t*>(gb + GROUP_OFF_COUNT);
        void* const* mems = *reinterpret_cast<void* const* const*>(gb + GROUP_OFF_MEMBERS);

        if (n >= 4 && n <= 512 && mems) {
            uint8_t is_comp = g_api.route_is_complete(tb + TASK_OFF_ROUTE);
            static constexpr uint32_t MAX_SAMPLES = 16;
            RouteCursor samples[MAX_SAMPLES];
            uint32_t scan_lim = (n < 32) ? n : 32;
            uint32_t valid = 0;

            for (uint32_t i = 0; i < scan_lim && valid < MAX_SAMPLES; ++i) {
                if (!mems[i]) continue;
                auto* mb = reinterpret_cast<const uint8_t*>(mems[i]);
                if (*reinterpret_cast<const uint8_t*>(mb + MEMBER_OFF_DETACHED) != 0) continue;
                RouteCursor c = *cur_p;
                g_api.route_project_member(&c, mems[i], is_comp);
                if (c.seg != nullptr) {
                    if (is_premature_sharp_jump(*cur_p, c)) {
                        c = project_member_clamped_to_base_seg(*cur_p, mems[i]);
                        g_stats.l2_hairpin_jumps_blocked.fetch_add(1, std::memory_order_relaxed);
                    }
                    samples[valid++] = c;
                }
            }

            if (valid >= 3) {
                for (uint32_t i = 1; i < valid; ++i) {
                    RouteCursor key = samples[i];
                    uint32_t j = i;
                    while (j > 0 && g_api.cursor_cmp(&key, &samples[j - 1]) != 0) {
                        samples[j] = samples[j - 1];
                        --j;
                    }
                    samples[j] = key;
                }
                // p25 (25th-percentile, min index 1) waits symmetrically for outer wing on 45-deg turns
                // while remaining 100% immune to a stuck/bumped leader m[0]!
                uint32_t qidx = valid / 4;
                if (qidx < 1) qidx = 1;
                const RouteCursor& p25 = samples[qidx];
                if (g_api.cursor_cmp(cur_p, &p25) != 0) {
                    *cur_p = p25;
                    g_stats.l2_cursor_advances.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
    }

    RouteCursor pre_orig = *cur_p;
    g_orig_task_pre2(task);
    if (is_premature_sharp_jump(pre_orig, *cur_p)) {
        // Also prevent vanilla task_pre2 (leader m[task+0x5C]) from teleporting across a 180-deg hairpin!
        *cur_p = pre_orig;
        g_stats.l2_hairpin_jumps_blocked.fetch_add(1, std::memory_order_relaxed);
    }
    tl_in_pre2 = false;
}

// ============================================================================
// 10. Hook 4: Layer 4 Stage-1 Anti-Bunching / Anti-Whipsaw (0x143272988)
// ============================================================================
struct TlsSegLookupState {
    void* seg_member;
    void* lookahead_seg;
    float member_x;
    float member_z;
    bool  valid;
};
static thread_local TlsSegLookupState g_tls_l4 = {nullptr, nullptr, 0.0f, 0.0f, false};

static void* __fastcall hooked_seg_lookup(uint64_t rcx_unused, const float* pt_xz, void* start_seg) {
    g_stats.l4_calls_total.fetch_add(1, std::memory_order_relaxed);
    void* ret = g_orig_seg_lookup(rcx_unused, pt_xz, start_seg);

    if (!g_enabled.load(std::memory_order_acquire) || !g_en_l4.load(std::memory_order_acquire) ||
        tl_airborne_dispatch || !pt_xz || !start_seg) {
        return ret;
    }

    uintptr_t ret_rva = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) - g_module_base;
    if (ret_rva == g_ret_leader_1 || ret_rva == g_ret_nonleader_1) {
        g_tls_l4 = { ret, start_seg, pt_xz[0], pt_xz[1], (ret != nullptr) };
        return ret;
    }

    if (ret_rva == g_ret_leader_2 || ret_rva == g_ret_nonleader_2) {
        bool match  = g_tls_l4.valid && (g_tls_l4.lookahead_seg == start_seg);
        void* seg_m = g_tls_l4.seg_member;
        float mx    = g_tls_l4.member_x;
        float mz    = g_tls_l4.member_z;
        g_tls_l4.valid = false;

        if (!match || !ret || !seg_m || ret == seg_m) return ret;
        g_stats.l4_diff_seg_pairs.fetch_add(1, std::memory_order_relaxed);

        const auto* pm = reinterpret_cast<const uint8_t*>(seg_m);
        const auto* pt = reinterpret_cast<const uint8_t*>(ret);
        int32_t sp_m = *reinterpret_cast<const int32_t*>(pm + SEG_OFF_SP_INLINE_CNT)
                     + *reinterpret_cast<const int32_t*>(pm + SEG_OFF_SP_HEAP_CNT);
        int32_t sp_t = *reinterpret_cast<const int32_t*>(pt + SEG_OFF_SP_INLINE_CNT)
                     + *reinterpret_cast<const int32_t*>(pt + SEG_OFF_SP_HEAP_CNT);
        float mtx = *reinterpret_cast<const float*>(pm + SEG_OFF_EXIT_TANGENT_X);
        float mtz = *reinterpret_cast<const float*>(pm + SEG_OFF_EXIT_TANGENT_Z);
        float ttx = *reinterpret_cast<const float*>(pt + SEG_OFF_EXIT_TANGENT_X);
        float ttz = *reinterpret_cast<const float*>(pt + SEG_OFF_EXIT_TANGENT_Z);

        Stage1Decision dec = evaluate_stage1_gate(sp_m, sp_t, mtx, mtz, ttx, ttz, mx, mz, pt_xz[0], pt_xz[1]);
        if (dec == Stage1Decision::KeepNormal) {
            // Audit Fix #4 + #4b: never route through Stage-1 exit-edge of a skipped sharp wedge
            // or when lookahead_seg (start_seg) has already turned > ~70 deg past seg_m!
            if (is_sharp_wedge_seg(seg_m) || is_sharp_wedge_seg(ret)) {
                dec = Stage1Decision::SkipSharpTurn;
            } else {
                const auto* pl = reinterpret_cast<const uint8_t*>(start_seg);
                float ltx = *reinterpret_cast<const float*>(pl + SEG_OFF_EXIT_TANGENT_X);
                float ltz = *reinterpret_cast<const float*>(pl + SEG_OFF_EXIT_TANGENT_Z);
                float nmx = 0.0f, nmz = 0.0f, nlx = 0.0f, nlz = 0.0f;
                if (norm2(-mtz, mtx, nmx, nmz) && norm2(-ltz, ltx, nlx, nlz) &&
                    (nmx * nlx + nmz * nlz < L4_SHARP_DOT_THRESH)) {
                    dec = Stage1Decision::SkipSharpTurn;
                }
            }
        }
        switch (dec) {
            case Stage1Decision::KeepSpecialNavmesh:
                g_stats.l4_kept_special.fetch_add(1, std::memory_order_relaxed);
                return ret;
            case Stage1Decision::SkipSharpTurn:
                g_stats.l4_skipped_sharp.fetch_add(1, std::memory_order_relaxed);
                return nullptr;
            case Stage1Decision::SkipBackwardSlot:
                g_stats.l4_skipped_backward.fetch_add(1, std::memory_order_relaxed);
                return nullptr;
            default:
                g_stats.l4_kept_normal.fetch_add(1, std::memory_order_relaxed);
                return ret;
        }
    }
    return ret;
}

// ============================================================================
// 10b. Hook 6: Native Shift ATTACK -> EXIT MOVE (7.0s Verified Melee Contact)
//              order_queue_ticker (RVA 0x03022EA8, 15B)
// ============================================================================
// Eliminates all 4 historical BSC ATTACK -> EXIT pitfalls natively:
//   1. Zero melee=true lag: reads Group+0xCF0 (0xD04/0xD08), rebuilt from scratch
//      every 100ms battle tick solely from physical weapon-reach contacts (0x1430B4688).
//   2. Target-specific & chase-safe: only accumulates dt_ms when Group+0xCF0 has
//      entry.target_unit == AttackOrder->target_root AND engaged_members >= min_engaged.
//   3. Zero stale 2nd-charge credit & instant manual RMB cancel: strictly scoped by
//      UnitRoot + monotonic order_serial (order+0x08). Any manual RMB or A2 gets a new serial.
//   4. Zero SC5 sticky-melee gap: at 7000ms (with queued MoveOrder next), synchronously
//      runs CA's arena_clear + group_stop_reset + group_member_stop before popping AttackOrder,
//      immediately breaking MeleeEngageOrder (Member+0x490) so MoveOrder pulls out cleanly.
struct AttackExitTrackerEntry {
    void*    unit_root    = nullptr;
    void*    target_root  = nullptr;
    uint32_t order_serial = 0;
    uint32_t engaged_ms   = 0;
    uint64_t stamp        = 0;
};

static constexpr size_t ATTACK_CACHE_CAP = 128;
static SRWLOCK g_attack_lock = SRWLOCK_INIT;
static AttackExitTrackerEntry g_attack_cache[ATTACK_CACHE_CAP];
static uint64_t g_attack_stamp = 1;
static std::atomic<uint32_t> g_attack_cache_live{0};

static void attack_cache_clear() {
    AcquireSRWLockExclusive(&g_attack_lock);
    for (size_t i = 0; i < ATTACK_CACHE_CAP; ++i) g_attack_cache[i] = {};
    g_attack_stamp = 1;
    g_attack_cache_live.store(0, std::memory_order_relaxed);
    ReleaseSRWLockExclusive(&g_attack_lock);
}

// Per-(unit_root, move_serial) initial-distance cache for seamless Shift MOVE -> ATTACK handoff
struct MoveHandoffEntry {
    void*    unit_root    = nullptr;
    uint32_t order_serial = 0;
    float    init_dist    = 0.0f;
    uint64_t stamp        = 0;
};
static constexpr size_t MOVE_HANDOFF_CAP = 128;
static SRWLOCK g_move_handoff_lock = SRWLOCK_INIT;
static MoveHandoffEntry g_move_handoff_cache[MOVE_HANDOFF_CAP];
static uint64_t g_move_handoff_stamp = 1;

static void move_handoff_cache_clear() {
    AcquireSRWLockExclusive(&g_move_handoff_lock);
    for (size_t i = 0; i < MOVE_HANDOFF_CAP; ++i) g_move_handoff_cache[i] = {};
    g_move_handoff_stamp = 1;
    ReleaseSRWLockExclusive(&g_move_handoff_lock);
}

static float move_handoff_get_or_init_dist(void* root, uint32_t serial, float cur_dist) {
    AcquireSRWLockExclusive(&g_move_handoff_lock);
    size_t match_idx = MOVE_HANDOFF_CAP, free_idx = MOVE_HANDOFF_CAP, oldest_idx = 0;
    uint64_t oldest_stamp = UINT64_MAX;
    for (size_t i = 0; i < MOVE_HANDOFF_CAP; ++i) {
        if (g_move_handoff_cache[i].unit_root == root) match_idx = i;
        if (g_move_handoff_cache[i].unit_root == nullptr && free_idx == MOVE_HANDOFF_CAP) free_idx = i;
        if (g_move_handoff_cache[i].stamp < oldest_stamp) {
            oldest_stamp = g_move_handoff_cache[i].stamp;
            oldest_idx = i;
        }
    }
    size_t idx = (match_idx < MOVE_HANDOFF_CAP) ? match_idx
               : ((free_idx < MOVE_HANDOFF_CAP) ? free_idx : oldest_idx);
    if (match_idx == MOVE_HANDOFF_CAP || g_move_handoff_cache[idx].order_serial != serial) {
        g_move_handoff_cache[idx] = { root, serial, cur_dist, ++g_move_handoff_stamp };
    } else {
        g_move_handoff_cache[idx].stamp = ++g_move_handoff_stamp;
    }
    float init_d = g_move_handoff_cache[idx].init_dist;
    ReleaseSRWLockExclusive(&g_move_handoff_lock);
    return init_d;
}

static bool compute_group_active_centroid(const void* grp, float& out_x, float& out_y, float& out_z) {
    if (!grp) return false;
    const auto* gb = reinterpret_cast<const uint8_t*>(grp);
    uint32_t n = *reinterpret_cast<const uint32_t*>(gb + GROUP_OFF_COUNT);
    void* const* mems = *reinterpret_cast<void* const* const*>(gb + GROUP_OFF_MEMBERS);
    if (n == 0u || n > 512u || !mems) return false;
    uint32_t step = (n > 32u) ? (n / 32u) : 1u;
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    uint32_t cnt = 0u;
    for (uint32_t i = 0u; i < n && cnt < 32u; i += step) {
        if (!mems[i]) continue;
        const auto* mb = reinterpret_cast<const uint8_t*>(mems[i]);
        if (*reinterpret_cast<const uint8_t*>(mb + MEMBER_OFF_DETACHED) != 0 && n > 1u) continue;
        float mx = *reinterpret_cast<const float*>(mb + MEMBER_OFF_POS_X);
        float my = *reinterpret_cast<const float*>(mb + MEMBER_OFF_POS_Y);
        float mz = *reinterpret_cast<const float*>(mb + MEMBER_OFF_POS_Z);
        if (!std::isfinite(mx) || !std::isfinite(my) || !std::isfinite(mz)) continue;
        sx += mx; sy += my; sz += mz;
        ++cnt;
    }
    if (cnt == 0u) return false;
    float inv = 1.0f / static_cast<float>(cnt);
    out_x = sx * inv;
    out_y = sy * inv;
    out_z = sz * inv;
    return true;
}

static void attack_cache_clear_root(void* root) {
    if (!root || g_attack_cache_live.load(std::memory_order_relaxed) == 0) return;
    AcquireSRWLockExclusive(&g_attack_lock);
    uint32_t live = 0;
    for (size_t i = 0; i < ATTACK_CACHE_CAP; ++i) {
        if (g_attack_cache[i].unit_root == root) {
            g_attack_cache[i] = {};
        } else if (g_attack_cache[i].unit_root != nullptr) {
            ++live;
        }
    }
    g_attack_cache_live.store(live, std::memory_order_relaxed);
    ReleaseSRWLockExclusive(&g_attack_lock);
}

static uint32_t attack_cache_update(
    void* root, uint32_t order_serial, void* target_root, uint32_t add_ms, bool* out_new_entry
) {
    if (out_new_entry) *out_new_entry = false;
    AcquireSRWLockExclusive(&g_attack_lock);
    size_t match_idx  = ATTACK_CACHE_CAP;
    size_t free_idx   = ATTACK_CACHE_CAP;
    size_t oldest_idx = 0;
    uint64_t oldest_stamp = UINT64_MAX;
    uint32_t live = 0;

    for (size_t i = 0; i < ATTACK_CACHE_CAP; ++i) {
        if (g_attack_cache[i].unit_root == root) {
            match_idx = i;
        }
        if (g_attack_cache[i].unit_root != nullptr) {
            ++live;
        } else if (free_idx == ATTACK_CACHE_CAP) {
            free_idx = i;
        }
        if (g_attack_cache[i].stamp < oldest_stamp) {
            oldest_stamp = g_attack_cache[i].stamp;
            oldest_idx = i;
        }
    }

    size_t idx = (match_idx < ATTACK_CACHE_CAP) ? match_idx
               : ((free_idx < ATTACK_CACHE_CAP) ? free_idx : oldest_idx);

    if (match_idx == ATTACK_CACHE_CAP ||
        g_attack_cache[idx].order_serial != order_serial ||
        g_attack_cache[idx].target_root  != target_root) {
        if (g_attack_cache[idx].unit_root == nullptr) ++live;
        g_attack_cache[idx] = { root, target_root, order_serial, add_ms, ++g_attack_stamp };
        if (out_new_entry) *out_new_entry = true;
    } else {
        g_attack_cache[idx].engaged_ms += add_ms;
        g_attack_cache[idx].stamp = ++g_attack_stamp;
    }
    uint32_t total_ms = g_attack_cache[idx].engaged_ms;
    g_attack_cache_live.store(live, std::memory_order_relaxed);
    ReleaseSRWLockExclusive(&g_attack_lock);
    return total_ms;
}

inline uint32_t query_group_target_engaged_members(const void* group, const void* target_root) {
    if (!group || !target_root) return 0u;
    const auto* gb = reinterpret_cast<const uint8_t*>(group);
    uint32_t cnt = *reinterpret_cast<const uint32_t*>(gb + GROUP_OFF_CF0_COUNT);
    if (cnt == 0 || cnt > 256u) return 0u;
    const auto* arr = *reinterpret_cast<const GroupContactEntry* const*>(gb + GROUP_OFF_CF0_DATA);
    if (!arr) return 0u;
    for (uint32_t i = 0; i < cnt; ++i) {
        if (arr[i].target_unit == target_root) {
            return arr[i].engaged_members;
        }
    }
    return 0u;
}

inline uint32_t compute_min_engaged_threshold(uint32_t member_count) {
    if (member_count <= 4u) return 1u;
    if (member_count < 30u) return 2u;
    return 3u;
}

static thread_local bool tl_in_queue_ticker = false;

static void __fastcall hooked_order_queue_ticker(void* queue_ctx) {
    g_stats.l6_queue_ticks.fetch_add(1, std::memory_order_relaxed);
    if (!g_enabled.load(std::memory_order_acquire) || !g_en_l6_attack_exit.load(std::memory_order_acquire) ||
        tl_in_queue_ticker || !queue_ctx ||
        g_api.vtable_attack_order == 0 || g_api.vtable_move_order == 0 ||
        g_api.vtable_melee_shorttask == 0 ||
        !g_api.arena_clear || !g_api.group_stop_reset || !g_api.group_member_stop) {
        g_orig_order_queue_ticker(queue_ctx);
        return;
    }

    tl_in_queue_ticker = true;

    auto* qb    = reinterpret_cast<uint8_t*>(queue_ctx);
    void* root  = *reinterpret_cast<void**>(qb + QUEUE_OFF_UNIT_ROOT);
    void* arena = *reinterpret_cast<void**>(qb + QUEUE_OFF_ARENA);
    uint32_t q_count = *reinterpret_cast<const uint32_t*>(qb + QUEUE_OFF_COUNT);
    uint32_t q_head  = *reinterpret_cast<const uint32_t*>(qb + QUEUE_OFF_HEAD);

    bool kept_active_melee_attack = false;
    bool triggered_attack_exit    = false;

    if (root && arena && q_count > 0 && q_count <= QUEUE_CAPACITY && q_head < QUEUE_CAPACITY) {
        uint8_t* head_slot  = qb + QUEUE_OFF_SLOTS + static_cast<size_t>(q_head) * QUEUE_SLOT_STRIDE;
        uint8_t* head_order = head_slot + SLOT_OFF_ORDER;

        uint8_t valid       = *(head_slot + SLOT_OFF_VALID);
        uint8_t started     = *(head_slot + SLOT_OFF_STARTED);
        uint8_t is_complete = *(head_slot + SLOT_OFF_IS_COMPLETE);
        uintptr_t head_vt   = *reinterpret_cast<const uintptr_t*>(head_order);

        if (valid == 1 && started == 1 && is_complete == 0 && head_vt == g_api.vtable_attack_order) {
            void* target_root = *reinterpret_cast<void* const*>(head_order + ORDER_OFF_ATTACK_TARGET);

            // Verify MeleeAttackShortTask is active in UnitRoot's arena (excludes ranged attacks!)
            // Note: order+0x48 is a non-null targeting descriptor (VT 0x03917108) even on field units,
            // while buildings/gates never appear in Group+0xCF0 (which only stores enemy UnitRoot*).
            auto* ab = reinterpret_cast<const uint8_t*>(arena);
            uint32_t task_cnt = *reinterpret_cast<const uint32_t*>(ab + ARENA_OFF_TASK_COUNT);
            bool is_melee_task = false;
            if (task_cnt > 0 && task_cnt <= 32u) {
                for (uint32_t ti = 0; ti < task_cnt; ++ti) {
                    void* tptr = *reinterpret_cast<void* const*>(
                        ab + ARENA_OFF_TASK_RECS + static_cast<size_t>(ti) * 0x10u);
                    if (tptr != nullptr &&
                        *reinterpret_cast<const uintptr_t*>(tptr) == g_api.vtable_melee_shorttask) {
                        is_melee_task = true;
                        break;
                    }
                }
            }

            if (target_root != nullptr && is_melee_task) {
                kept_active_melee_attack = true;
                uint32_t serial = *reinterpret_cast<const uint32_t*>(head_order + ORDER_OFF_SERIAL);
                void* grp = *reinterpret_cast<void* const*>(
                    reinterpret_cast<const uint8_t*>(root) + ROOT_OFF_GROUP);

                uint32_t grp_cnt = grp
                    ? *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(grp) + GROUP_OFF_COUNT)
                    : 0u;
                uint32_t min_eng = compute_min_engaged_threshold(grp_cnt);
                uint32_t eng_now = query_group_target_engaged_members(grp, target_root);

                uint32_t dt_ms = g_api.global_tick_ms ? *g_api.global_tick_ms : 100u;
                if (dt_ms == 0u || dt_ms > 500u) dt_ms = 100u;
                uint32_t add_ms = (eng_now >= min_eng) ? dt_ms : 0u;

                bool is_new = false;
                uint32_t total_ms = attack_cache_update(root, serial, target_root, add_ms, &is_new);
                if (is_new) {
                    g_stats.l6_attack_tracked.fetch_add(1, std::memory_order_relaxed);
                }
                if (add_ms > 0u) {
                    g_stats.l6_attack_engaged_ticks.fetch_add(1, std::memory_order_relaxed);
                }

                // Trigger ONLY when player queued a MoveOrder immediately after this AttackOrder (no looping!)
                uint32_t hold_ms = g_attack_exit_hold_ms.load(std::memory_order_relaxed);
                if (q_count >= 2u && total_ms >= hold_ms && grp != nullptr) {
                    uint32_t next_idx = (q_head + 1u >= QUEUE_CAPACITY) ? 0u : (q_head + 1u);
                    uint8_t* next_slot  = qb + QUEUE_OFF_SLOTS + static_cast<size_t>(next_idx) * QUEUE_SLOT_STRIDE;
                    uint8_t* next_order = next_slot + SLOT_OFF_ORDER;
                    if (*(next_slot + SLOT_OFF_VALID) == 1 &&
                        *reinterpret_cast<const uintptr_t*>(next_order) == g_api.vtable_move_order) {
                        // Synchronous 3-step native teardown eliminates SC5 sticky melee gap:
                        //   1) Destruct MeleeAttackShortTask in UnitRoot+0x2FA0
                        //   2) Destruct GroupMeleeAttackOrder (+0x8F0) & MeleeSubtask (+0x848)
                        //   3) Cancel Member+0x490 MeleeEngageOrder on all soldiers
                        //   4) Mark AttackOrder complete -> orig ticker cleanly pops to queued MoveOrder!
                        g_api.arena_clear(arena, 0u);
                        g_api.group_stop_reset(grp);
                        g_api.group_member_stop(grp, 0u);
                        *(head_slot + SLOT_OFF_IS_COMPLETE) = 1;
                        attack_cache_clear_root(root);
                        triggered_attack_exit = true;
                        g_stats.l6_attack_exits_triggered.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            }
        } else if (g_en_l6_move_to_attack.load(std::memory_order_acquire) &&
                   valid == 1 && started == 1 && is_complete == 0 &&
                   head_vt == g_api.vtable_move_order && q_count >= 2u &&
                   g_api.resolve_world_pos != nullptr) {
            // Seamless Shift MOVE -> ATTACK Handoff (eliminates vanilla 2-4s stop-and-reform stall before AttackOrder!):
            // Because AttackOrder->vt[0x38] returns 0 (non-chainable), vanilla MoveOrder waits until every soldier
            // brakes to 0 m/s and reforms at the exact waypoint before starting AttackOrder.
            // Handing off right before deceleration (~1.25s travel / 7..13m, capped at 40% of initial distance)
            // preserves full momentum into the AttackOrder charge while keeping the unit's planned flanking arc!
            uint32_t next_idx = (q_head + 1u >= QUEUE_CAPACITY) ? 0u : (q_head + 1u);
            uint8_t* next_slot  = qb + QUEUE_OFF_SLOTS + static_cast<size_t>(next_idx) * QUEUE_SLOT_STRIDE;
            uint8_t* next_order = next_slot + SLOT_OFF_ORDER;
            uint32_t active_ticks = *reinterpret_cast<const uint32_t*>(head_slot + SLOT_OFF_ACTIVE_TICKS);

            if (*(next_slot + SLOT_OFF_VALID) == 1 &&
                *reinterpret_cast<const uintptr_t*>(next_order) == g_api.vtable_attack_order &&
                *reinterpret_cast<void* const*>(next_order + ORDER_OFF_ATTACK_TARGET) != nullptr) {
                void* grp = *reinterpret_cast<void* const*>(
                    reinterpret_cast<const uint8_t*>(root) + ROOT_OFF_GROUP);
                float cx = 0.0f, cy = 0.0f, cz = 0.0f;
                if (compute_group_active_centroid(grp, cx, cy, cz)) {
                    float pos4[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                    float* dst = g_api.resolve_world_pos(head_order + ORDER_OFF_MOVE_POS_REC, pos4);
                    float dx = dst[0] - cx;
                    float dy = std::fabs(dst[1] - cy);
                    float dz = dst[2] - cz;
                    float dist_xz = std::sqrt(dx * dx + dz * dz);
                    uint32_t m_serial = *reinterpret_cast<const uint32_t*>(head_order + ORDER_OFF_SERIAL);
                    float init_dist = move_handoff_get_or_init_dist(root, m_serial, dist_xz);

                    if (active_ticks >= 3u && dy < 5.0f) {
                        float spd = g_api.get_group_speed ? g_api.get_group_speed(grp, 1u, 0u) : 6.0f;
                        if (!(spd >= 1.0f && spd <= 25.0f)) spd = 6.0f;
                        float commit_r = spd * 1.35f;
                        if (commit_r < 7.0f)  commit_r = 7.0f;
                        if (commit_r > 13.0f) commit_r = 13.0f;
                        float prop_cap = init_dist * 0.40f;
                        if (prop_cap < 3.0f) prop_cap = 3.0f;
                        if (commit_r > prop_cap) commit_r = prop_cap;

                        if (dist_xz <= commit_r) {
                            // Clear MoveShortTask and mark MoveOrder complete WITHOUT stopping members,
                            // so soldiers keep full stride directly into AttackOrder on the next tick!
                            g_api.arena_clear(arena, 0u);
                            *(head_slot + SLOT_OFF_IS_COMPLETE) = 1;
                            g_stats.l6_move_to_attack_handoffs.fetch_add(1, std::memory_order_relaxed);
                        }
                    }
                }
            }
        }
    }

    if (!kept_active_melee_attack && root != nullptr) {
        attack_cache_clear_root(root);
    }

    g_orig_order_queue_ticker(queue_ctx);

    // Critical native handoff (proven on 1cc5f0d2):
    //   g_orig_order_queue_ticker clears *(uint16_t*)(qb + 0x2D1C) = 0 on exit.
    //   Setting it to 0x0101 AFTER AttackOrder pops to the queued MoveOrder causes
    //   UnitRoot::update -> FUN_143021c9c (next tick) to fire CA's exact NewPlayerOrder
    //   event (0x1F58), cleanly transitioning UnitRoot+0x3C78 FSM out of AUTO_MELEE_COMBAT
    //   so FUN_143002628 / FUN_143026b90 does NOT wipe the queued MoveOrder at ticks=2!
    if (triggered_attack_exit) {
        *reinterpret_cast<uint16_t*>(qb + QUEUE_OFF_NEW_ORDER_FLG) = 0x0101u;
    }

    tl_in_queue_ticker = false;
}

// ============================================================================
// 11. Thread-Safe Suspend/Patch/Resume Installer & Byte-Exact Rollback
// ============================================================================
static const BuildProfile* match_pe_build_profile(HMODULE mod) {
    if (!mod) return nullptr;
    auto* base = reinterpret_cast<const uint8_t*>(mod);
    auto* dos  = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;
    auto* nt   = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return nullptr;
    if (nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) return nullptr;
    return find_build_profile(nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
}

static std::vector<HANDLE> suspend_other_threads() {
    std::vector<HANDLE> suspended;
    DWORD pid = GetCurrentProcessId();
    DWORD tid = GetCurrentThreadId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return suspended;

    THREADENTRY32 te = {};
    te.dwSize = sizeof(te);
    if (Thread32First(snap, &te)) {
        do {
            if (te.th32OwnerProcessID == pid && te.th32ThreadID != tid) {
                HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID);
                if (h) {
                    if (SuspendThread(h) != static_cast<DWORD>(-1)) suspended.push_back(h);
                    else CloseHandle(h);
                }
            }
        } while (Thread32Next(snap, &te));
    }
    CloseHandle(snap);
    return suspended;
}

static void resume_other_threads(std::vector<HANDLE>& threads) {
    for (HANDLE h : threads) {
        ResumeThread(h);
        CloseHandle(h);
    }
    threads.clear();
}

static bool any_thread_rip_inside(const std::vector<HANDLE>& threads, const HookSlot* slots, size_t count) {
    for (HANDLE h : threads) {
        CONTEXT ctx = {};
        ctx.ContextFlags = CONTEXT_CONTROL;
        if (!GetThreadContext(h, &ctx)) continue;
        uintptr_t rip = static_cast<uintptr_t>(ctx.Rip);
        for (size_t i = 0; i < count; ++i) {
            if (!slots[i].target) continue;
            uintptr_t s = reinterpret_cast<uintptr_t>(slots[i].target);
            if (rip >= s && rip < s + slots[i].stolen_len) return true;
        }
    }
    return false;
}

static int install_hooks_custom(
    uintptr_t mod_base,
    uint8_t* t_l3,  const uint8_t* exp_l3,  size_t len_l3,
    uint8_t* t_l2d, const uint8_t* exp_l2d, size_t len_l2d,
    uint8_t* t_l2p, const uint8_t* exp_l2p, size_t len_l2p,
    uint8_t* t_l4,  const uint8_t* exp_l4,  size_t len_l4,
    uint8_t* t_l1,  const uint8_t* exp_l1,  size_t len_l1,
    uint8_t* t_l6,  const uint8_t* exp_l6,  size_t len_l6,
    const NativeApis& apis
) {
    if (g_installed.load()) return 0;

    struct Spec { uint8_t* t; const uint8_t* exp; size_t len; void* detour; };
    Spec specs[NUM_HOOKS] = {
        { t_l3,  exp_l3,  len_l3,  reinterpret_cast<void*>(&hooked_corridor_slot_engine) },
        { t_l2d, exp_l2d, len_l2d, reinterpret_cast<void*>(&hooked_group_dispatch) },
        { t_l2p, exp_l2p, len_l2p, reinterpret_cast<void*>(&hooked_task_pre2) },
        { t_l4,  exp_l4,  len_l4,  reinterpret_cast<void*>(&hooked_seg_lookup) },
        { t_l1,  exp_l1,  len_l1,  reinterpret_cast<void*>(&hooked_route_eval) },
        { t_l6,  exp_l6,  len_l6,  reinterpret_cast<void*>(&hooked_order_queue_ticker) },
    };

    for (size_t i = 0; i < NUM_HOOKS; ++i) {
        if (!specs[i].t || specs[i].len < 14 || specs[i].len > 32) {
            g_last_error.store(-10 - static_cast<int>(i));
            return -10 - static_cast<int>(i);
        }
        if (specs[i].exp && std::memcmp(specs[i].t, specs[i].exp, specs[i].len) != 0) {
            g_last_error.store(-20 - static_cast<int>(i));
            return -20 - static_cast<int>(i);
        }
    }

    if (!g_tramp_block) {
        g_tramp_block = reinterpret_cast<uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!g_tramp_block) {
            g_last_error.store(-30);
            return -30;
        }
    }
    uint8_t* tramp_block = g_tramp_block;

    for (size_t i = 0; i < NUM_HOOKS; ++i) {
        g_hooks[i].target     = specs[i].t;
        g_hooks[i].stolen_len = specs[i].len;
        g_hooks[i].detour     = specs[i].detour;
        g_hooks[i].trampoline = tramp_block + i * 64;
        std::memcpy(g_hooks[i].orig_bytes, specs[i].t, specs[i].len);
        std::memcpy(g_hooks[i].trampoline, specs[i].t, specs[i].len);
        write_abs_jmp14(g_hooks[i].trampoline + specs[i].len,
                        reinterpret_cast<uintptr_t>(specs[i].t + specs[i].len));
    }
    FlushInstructionCache(GetCurrentProcess(), tramp_block, NUM_HOOKS * 64);

    g_module_base               = mod_base;
    g_api                       = apis;
    g_orig_corridor_slot_engine = reinterpret_cast<CorridorSlotEngineFn>(g_hooks[0].trampoline);
    g_orig_group_dispatch       = reinterpret_cast<GroupDispatchFn>(g_hooks[1].trampoline);
    g_orig_task_pre2            = reinterpret_cast<TaskPre2Fn>(g_hooks[2].trampoline);
    g_orig_seg_lookup           = reinterpret_cast<SegLookupFn>(g_hooks[3].trampoline);
    g_orig_route_eval           = reinterpret_cast<RouteEvalFn>(g_hooks[4].trampoline);
    g_orig_order_queue_ticker   = reinterpret_cast<OrderQueueTickerFn>(g_hooks[5].trampoline);
    task_cache_clear();
    attack_cache_clear();
    move_handoff_cache_clear();

    std::vector<HANDLE> suspended;
    bool safe_to_patch = false;
    for (int attempt = 0; attempt < 20; ++attempt) {
        suspended = suspend_other_threads();
        if (!any_thread_rip_inside(suspended, g_hooks, NUM_HOOKS)) {
            safe_to_patch = true;
            break;
        }
        resume_other_threads(suspended);
        Sleep(1);
    }
    if (!safe_to_patch) {
        for (size_t i = 0; i < NUM_HOOKS; ++i) g_hooks[i] = {};
        g_last_error.store(-31);
        return -31;
    }

    size_t patched = 0;
    for (; patched < NUM_HOOKS; ++patched) {
        DWORD old_prot = 0;
        if (!VirtualProtect(g_hooks[patched].target, g_hooks[patched].stolen_len,
                            PAGE_EXECUTE_READWRITE, &old_prot)) {
            break;
        }
        uint8_t patch[32];
        std::memset(patch, 0x90, sizeof(patch));
        write_abs_jmp14(patch, reinterpret_cast<uintptr_t>(g_hooks[patched].detour));
        std::memcpy(g_hooks[patched].target, patch, g_hooks[patched].stolen_len);
        FlushInstructionCache(GetCurrentProcess(), g_hooks[patched].target, g_hooks[patched].stolen_len);
        DWORD tmp = 0;
        VirtualProtect(g_hooks[patched].target, g_hooks[patched].stolen_len, old_prot, &tmp);
        g_hooks[patched].active = true;
    }

    if (patched < NUM_HOOKS) {
        for (size_t j = 0; j < patched; ++j) {
            DWORD old_prot = 0;
            if (VirtualProtect(g_hooks[j].target, g_hooks[j].stolen_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
                std::memcpy(g_hooks[j].target, g_hooks[j].orig_bytes, g_hooks[j].stolen_len);
                FlushInstructionCache(GetCurrentProcess(), g_hooks[j].target, g_hooks[j].stolen_len);
                DWORD tmp = 0;
                VirtualProtect(g_hooks[j].target, g_hooks[j].stolen_len, old_prot, &tmp);
            }
            g_hooks[j].active = false;
        }
        resume_other_threads(suspended);
        for (size_t i = 0; i < NUM_HOOKS; ++i) g_hooks[i] = {};
        g_last_error.store(-40 - static_cast<int>(patched));
        return -40 - static_cast<int>(patched);
    }

    g_installed.store(true, std::memory_order_release);
    g_enabled.store(true, std::memory_order_release);
    g_last_error.store(0);
    resume_other_threads(suspended);
    return 0;
}

static int uninstall_all_hooks() {
    if (!g_installed.load()) return 0;
    g_enabled.store(false, std::memory_order_release);

    std::vector<HANDLE> suspended;
    for (int attempt = 0; attempt < 20; ++attempt) {
        suspended = suspend_other_threads();
        if (!any_thread_rip_inside(suspended, g_hooks, NUM_HOOKS)) break;
        resume_other_threads(suspended);
        Sleep(1);
    }

    for (size_t i = 0; i < NUM_HOOKS; ++i) {
        if (!g_hooks[i].active || !g_hooks[i].target) continue;
        DWORD old_prot = 0;
        if (VirtualProtect(g_hooks[i].target, g_hooks[i].stolen_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
            std::memcpy(g_hooks[i].target, g_hooks[i].orig_bytes, g_hooks[i].stolen_len);
            FlushInstructionCache(GetCurrentProcess(), g_hooks[i].target, g_hooks[i].stolen_len);
            DWORD tmp = 0;
            VirtualProtect(g_hooks[i].target, g_hooks[i].stolen_len, old_prot, &tmp);
        }
        g_hooks[i].active = false;
    }

    g_installed.store(false, std::memory_order_release);
    task_cache_clear();
    attack_cache_clear();
    move_handoff_cache_clear();
    resume_other_threads(suspended);
    return 0;
}

} // namespace bsc_v4

// ============================================================================
// 12. Exported C ABI
// ============================================================================
extern "C" {

struct BscV4StatsSnapshot {
    uint64_t l1_route_eval_calls;
    uint64_t l1_wedge_skips;
    uint64_t l1_wedge_kept_gentle;
    uint64_t l1_wedge_kept_special;
    uint64_t l3_calls;
    uint64_t l3_fold_cuts;
    uint64_t l3_extrap_ranks;
    uint64_t l3_wall_rollbacks;
    uint64_t l3_fallback_legacy;
    uint64_t l2_dispatch_calls;
    uint64_t l2_reassign_triggers;
    uint64_t l2_reassign_skip_special;
    uint64_t l2_pre2_calls;
    uint64_t l2_cursor_advances;
    uint64_t l4_calls_total;
    uint64_t l4_diff_seg_pairs;
    uint64_t l4_skipped_sharp;
    uint64_t l4_skipped_backward;
    uint64_t l4_kept_special;
    uint64_t l4_kept_normal;
    uint64_t l2_hairpin_jumps_blocked;
    uint64_t airborne_skips;
    uint64_t l6_queue_ticks;
    uint64_t l6_attack_tracked;
    uint64_t l6_attack_engaged_ticks;
    uint64_t l6_attack_exits_triggered;
    uint64_t l6_move_to_attack_handoffs;
};

__declspec(dllexport) int __stdcall bsc_v4_install_default() {
    if (bsc_v4::g_installed.load(std::memory_order_acquire)) {
        // Safe re-entry on subsequent battles in the same Warhammer3.exe process:
        // flush stale per-unit pointer caches from prior battle without re-patching.
        bsc_v4::task_cache_clear();
        bsc_v4::attack_cache_clear();
        bsc_v4::move_handoff_cache_clear();
        bsc_v4::g_enabled.store(true, std::memory_order_release);
        return 0;
    }
    HMODULE exe = GetModuleHandleW(nullptr);
    const bsc_v4::BuildProfile* prof = bsc_v4::match_pe_build_profile(exe);
    if (!prof) {
        bsc_v4::g_last_error.store(-1);
        return -1;
    }
    // Pin this DLL in Warhammer3.exe before installing detours so Lua closing its
    // battle lua_State between battles can never FreeLibrary active trampolines!
    HMODULE self_mod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&bsc_v4_install_default),
        &self_mod
    );
    uintptr_t base = reinterpret_cast<uintptr_t>(exe);
    bsc_v4::g_active_profile  = prof;
    bsc_v4::g_ret_leader_1    = prof->rva_ret_leader_1;
    bsc_v4::g_ret_leader_2    = prof->rva_ret_leader_2;
    bsc_v4::g_ret_nonleader_1 = prof->rva_ret_nonleader_1;
    bsc_v4::g_ret_nonleader_2 = prof->rva_ret_nonleader_2;

    bsc_v4::NativeApis apis;
    apis.resolve_world_pos      = reinterpret_cast<bsc_v4::ResolveWorldPosFn>(base + prof->rva_resolve_world_pos);
    apis.get_group_speed        = reinterpret_cast<bsc_v4::GetGroupSpeedFn>(base + prof->rva_get_group_speed);
    apis.lookahead_radius       = reinterpret_cast<bsc_v4::LookaheadRadiusFn>(base + prof->rva_lookahead_radius);
    apis.route_is_complete      = reinterpret_cast<bsc_v4::RouteIsCompleteFn>(base + prof->rva_route_is_complete);
    apis.slice_free             = reinterpret_cast<bsc_v4::SliceFreeFn>(base + prof->rva_slice_free);
    apis.slot_reassign          = reinterpret_cast<bsc_v4::SlotReassignFn>(base + prof->rva_slot_reassign);
    apis.route_project_member   = reinterpret_cast<bsc_v4::RouteProjectMemberFn>(base + prof->rva_route_project_member);
    apis.cursor_cmp             = reinterpret_cast<bsc_v4::CursorCmpFn>(base + prof->rva_cursor_cmp);
    apis.heading_table          = reinterpret_cast<const float*>(base + prof->rva_heading_table);
    apis.arena_clear            = reinterpret_cast<bsc_v4::ArenaClearFn>(base + prof->rva_arena_clear);
    apis.group_stop_reset       = reinterpret_cast<bsc_v4::GroupStopResetFn>(base + prof->rva_group_stop_reset);
    apis.group_member_stop      = reinterpret_cast<bsc_v4::GroupMemberStopFn>(base + prof->rva_group_member_stop);
    apis.global_tick_ms         = reinterpret_cast<const uint32_t*>(base + prof->rva_global_tick_ms);
    apis.vtable_attack_order    = base + prof->rva_vtable_attack_order;
    apis.vtable_move_order      = base + prof->rva_vtable_move_order;
    apis.vtable_melee_shorttask = base + prof->rva_vtable_melee_shorttask;

    int rc = bsc_v4::install_hooks_custom(
        base,
        reinterpret_cast<uint8_t*>(base + prof->rva_corridor_slot_engine), bsc_v4::PROLOGUE_CORRIDOR_SLOT_ENGINE, sizeof(bsc_v4::PROLOGUE_CORRIDOR_SLOT_ENGINE),
        reinterpret_cast<uint8_t*>(base + prof->rva_group_dispatch),       bsc_v4::PROLOGUE_GROUP_DISPATCH,       sizeof(bsc_v4::PROLOGUE_GROUP_DISPATCH),
        reinterpret_cast<uint8_t*>(base + prof->rva_task_pre2),            bsc_v4::PROLOGUE_TASK_PRE2,            sizeof(bsc_v4::PROLOGUE_TASK_PRE2),
        reinterpret_cast<uint8_t*>(base + prof->rva_seg_lookup),           bsc_v4::PROLOGUE_SEG_LOOKUP,           sizeof(bsc_v4::PROLOGUE_SEG_LOOKUP),
        reinterpret_cast<uint8_t*>(base + prof->rva_route_eval),           bsc_v4::PROLOGUE_ROUTE_EVAL,           sizeof(bsc_v4::PROLOGUE_ROUTE_EVAL),
        reinterpret_cast<uint8_t*>(base + prof->rva_order_queue_ticker),   bsc_v4::PROLOGUE_ORDER_QUEUE_TICKER,   sizeof(bsc_v4::PROLOGUE_ORDER_QUEUE_TICKER),
        apis
    );
    if (rc != 0) bsc_v4::g_active_profile = nullptr;
    return rc;
}

__declspec(dllexport) const char* __stdcall bsc_v4_get_active_profile() {
    return bsc_v4::g_active_profile ? bsc_v4::g_active_profile->id : "none";
}

__declspec(dllexport) int __stdcall bsc_v4_enable() {
    if (!bsc_v4::g_installed.load()) return -100;
    bsc_v4::g_enabled.store(true, std::memory_order_release);
    return 0;
}

__declspec(dllexport) int __stdcall bsc_v4_disable() {
    bsc_v4::g_enabled.store(false, std::memory_order_release);
    return 0;
}

__declspec(dllexport) int __stdcall bsc_v4_set_flags(uint32_t mask) {
    // bit 0 = L3, bit 1 = L2 reassign, bit 2 = L2 cursor, bit 3 = L4, bit 4 = L1 wedge skip,
    // bit 5 = L6 attack->exit 7s, bit 6 = L6 seamless move->attack handoff
    bsc_v4::g_en_l3.store((mask & 1u) != 0, std::memory_order_release);
    bsc_v4::g_en_l2_reassign.store((mask & 2u) != 0, std::memory_order_release);
    bsc_v4::g_en_l2_cursor.store((mask & 4u) != 0, std::memory_order_release);
    bsc_v4::g_en_l4.store((mask & 8u) != 0, std::memory_order_release);
    bsc_v4::g_en_l1_wedge_skip.store((mask & 16u) != 0, std::memory_order_release);
    bsc_v4::g_en_l6_attack_exit.store((mask & 32u) != 0, std::memory_order_release);
    bsc_v4::g_en_l6_move_to_attack.store((mask & 64u) != 0, std::memory_order_release);
    return 0;
}

__declspec(dllexport) int __stdcall bsc_v4_set_attack_exit_ms(uint32_t ms) {
    if (ms < 500u || ms > 30000u) return -1;
    bsc_v4::g_attack_exit_hold_ms.store(ms, std::memory_order_release);
    return 0;
}

__declspec(dllexport) int __stdcall bsc_v4_uninstall() {
    return bsc_v4::uninstall_all_hooks();
}

__declspec(dllexport) int __stdcall bsc_v4_get_last_error() {
    return bsc_v4::g_last_error.load();
}

__declspec(dllexport) void __stdcall bsc_v4_get_stats(BscV4StatsSnapshot* out) {
    if (!out) return;
    out->l1_route_eval_calls       = bsc_v4::g_stats.l1_route_eval_calls.load();
    out->l1_wedge_skips            = bsc_v4::g_stats.l1_wedge_skips.load();
    out->l1_wedge_kept_gentle      = bsc_v4::g_stats.l1_wedge_kept_gentle.load();
    out->l1_wedge_kept_special     = bsc_v4::g_stats.l1_wedge_kept_special.load();
    out->l3_calls                  = bsc_v4::g_stats.l3_calls.load();
    out->l3_fold_cuts              = bsc_v4::g_stats.l3_fold_cuts.load();
    out->l3_extrap_ranks           = bsc_v4::g_stats.l3_extrap_ranks.load();
    out->l3_wall_rollbacks         = bsc_v4::g_stats.l3_wall_rollbacks.load();
    out->l3_fallback_legacy        = bsc_v4::g_stats.l3_fallback_legacy.load();
    out->l2_dispatch_calls         = bsc_v4::g_stats.l2_dispatch_calls.load();
    out->l2_reassign_triggers      = bsc_v4::g_stats.l2_reassign_triggers.load();
    out->l2_reassign_skip_special  = bsc_v4::g_stats.l2_reassign_skip_special.load();
    out->l2_pre2_calls             = bsc_v4::g_stats.l2_pre2_calls.load();
    out->l2_cursor_advances        = bsc_v4::g_stats.l2_cursor_advances.load();
    out->l4_calls_total            = bsc_v4::g_stats.l4_calls_total.load();
    out->l4_diff_seg_pairs         = bsc_v4::g_stats.l4_diff_seg_pairs.load();
    out->l4_skipped_sharp          = bsc_v4::g_stats.l4_skipped_sharp.load();
    out->l4_skipped_backward       = bsc_v4::g_stats.l4_skipped_backward.load();
    out->l4_kept_special           = bsc_v4::g_stats.l4_kept_special.load();
    out->l4_kept_normal            = bsc_v4::g_stats.l4_kept_normal.load();
    out->l2_hairpin_jumps_blocked  = bsc_v4::g_stats.l2_hairpin_jumps_blocked.load();
    out->airborne_skips            = bsc_v4::g_stats.airborne_skips.load();
    out->l6_queue_ticks              = bsc_v4::g_stats.l6_queue_ticks.load();
    out->l6_attack_tracked           = bsc_v4::g_stats.l6_attack_tracked.load();
    out->l6_attack_engaged_ticks     = bsc_v4::g_stats.l6_attack_engaged_ticks.load();
    out->l6_attack_exits_triggered   = bsc_v4::g_stats.l6_attack_exits_triggered.load();
    out->l6_move_to_attack_handoffs  = bsc_v4::g_stats.l6_move_to_attack_handoffs.load();
}

} // extern "C"

// ============================================================================
// 13. Native Lua 5.1 C-Module Entry (WH3 Host float32 lua_Number ABI)
//     Loaded directly by script/battle/mod/better_shift_command.lua via
//     package.loadlib(".\\bsc_native_shift.dll", "luaopen_bsc_native_shift").
//     Zero external injector, zero proxy DLL, zero bundled Lua VM!
// ============================================================================
struct lua_State;

namespace bsc_lua51 {

using Number    = float; // Verified on Warhammer3.exe 1cc5f0d2 (lua_pushnumber @ RVA 0x0183AC88: movss [rax], xmm1)
using CFunction = int (*)(lua_State*);

struct Api {
    void        (*createtable)(lua_State*, int, int)             = nullptr;
    void        (*pushcclosure)(lua_State*, CFunction, int)      = nullptr;
    void        (*setfield)(lua_State*, int, const char*)        = nullptr;
    void        (*pushnumber)(lua_State*, Number)                = nullptr;
    void        (*pushlstring)(lua_State*, const char*, size_t)  = nullptr;
    void        (*pushboolean)(lua_State*, int)                  = nullptr;
    void        (*pushnil)(lua_State*)                           = nullptr;
    Number      (*tonumber)(lua_State*, int)                     = nullptr;
    int         (*gettop)(lua_State*)                            = nullptr;
    int         (*type)(lua_State*, int)                         = nullptr;
};

static Api g_lua;
static SRWLOCK g_lua_lock = SRWLOCK_INIT;
static bool g_lua_bound = false;

template <typename Fn>
static bool bind_sym(HMODULE exe, const char* name, Fn& out) {
    FARPROC p = GetProcAddress(exe, name);
    if (!p) return false;
    static_assert(sizeof(Fn) == sizeof(p), "fn ptr size");
    std::memcpy(&out, &p, sizeof(out));
    return true;
}

static bool bind_host_lua() {
    AcquireSRWLockExclusive(&g_lua_lock);
    if (g_lua_bound) {
        ReleaseSRWLockExclusive(&g_lua_lock);
        return true;
    }
    HMODULE exe = GetModuleHandleW(nullptr);
    Api a;
    bool ok = exe != nullptr
        && bind_sym(exe, "lua_createtable",  a.createtable)
        && bind_sym(exe, "lua_pushcclosure", a.pushcclosure)
        && bind_sym(exe, "lua_setfield",     a.setfield)
        && bind_sym(exe, "lua_pushnumber",   a.pushnumber)
        && bind_sym(exe, "lua_pushlstring",  a.pushlstring)
        && bind_sym(exe, "lua_pushboolean",  a.pushboolean)
        && bind_sym(exe, "lua_pushnil",      a.pushnil)
        && bind_sym(exe, "lua_tonumber",     a.tonumber)
        && bind_sym(exe, "lua_gettop",       a.gettop)
        && bind_sym(exe, "lua_type",         a.type);
    if (ok) {
        g_lua = a;
        g_lua_bound = true;
    }
    ReleaseSRWLockExclusive(&g_lua_lock);
    return ok;
}

static int l_version(lua_State* L) {
    static constexpr const char kVer[] = "2.0.0-native-1cc5f0d2";
    g_lua.pushlstring(L, kVer, sizeof(kVer) - 1);
    return 1;
}

static int l_profile(lua_State* L) {
    const char* p = bsc_v4_get_active_profile();
    g_lua.pushlstring(L, p, std::strlen(p));
    return 1;
}

static int l_install(lua_State* L) {
    g_lua.pushnumber(L, static_cast<Number>(bsc_v4_install_default()));
    return 1;
}

static int l_enable(lua_State* L) {
    g_lua.pushnumber(L, static_cast<Number>(bsc_v4_enable()));
    return 1;
}

static int l_disable(lua_State* L) {
    g_lua.pushnumber(L, static_cast<Number>(bsc_v4_disable()));
    return 1;
}

static int l_uninstall(lua_State* L) {
    g_lua.pushnumber(L, static_cast<Number>(bsc_v4_uninstall()));
    return 1;
}

static int l_get_last_error(lua_State* L) {
    g_lua.pushnumber(L, static_cast<Number>(bsc_v4_get_last_error()));
    return 1;
}

static int l_set_flags(lua_State* L) {
    if (g_lua.gettop(L) < 1 || g_lua.type(L, 1) != 3 /* LUA_TNUMBER */) {
        g_lua.pushnumber(L, -2.0f);
        return 1;
    }
    Number v = g_lua.tonumber(L, 1);
    if (!std::isfinite(v) || v < 0.0f || v > 16777215.0f) {
        g_lua.pushnumber(L, -2.0f);
        return 1;
    }
    g_lua.pushnumber(L, static_cast<Number>(bsc_v4_set_flags(static_cast<uint32_t>(v))));
    return 1;
}

static int l_set_attack_exit_ms(lua_State* L) {
    if (g_lua.gettop(L) < 1 || g_lua.type(L, 1) != 3 /* LUA_TNUMBER */) {
        g_lua.pushnumber(L, -2.0f);
        return 1;
    }
    Number v = g_lua.tonumber(L, 1);
    if (!std::isfinite(v) || v < 0.0f || v > 100000.0f) {
        g_lua.pushnumber(L, -1.0f);
        return 1;
    }
    g_lua.pushnumber(L, static_cast<Number>(bsc_v4_set_attack_exit_ms(static_cast<uint32_t>(v))));
    return 1;
}

static int l_get_stats(lua_State* L) {
    BscV4StatsSnapshot st = {};
    bsc_v4_get_stats(&st);
    g_lua.createtable(L, 0, 27);
    auto set_u64 = [&](const char* key, uint64_t val) {
        g_lua.pushnumber(L, static_cast<Number>(val));
        g_lua.setfield(L, -2, key);
    };
    set_u64("l1_route_eval_calls",       st.l1_route_eval_calls);
    set_u64("l1_wedge_skips",            st.l1_wedge_skips);
    set_u64("l1_wedge_kept_gentle",      st.l1_wedge_kept_gentle);
    set_u64("l1_wedge_kept_special",     st.l1_wedge_kept_special);
    set_u64("l3_calls",                  st.l3_calls);
    set_u64("l3_fold_cuts",              st.l3_fold_cuts);
    set_u64("l3_extrap_ranks",           st.l3_extrap_ranks);
    set_u64("l3_wall_rollbacks",         st.l3_wall_rollbacks);
    set_u64("l3_fallback_legacy",        st.l3_fallback_legacy);
    set_u64("l2_dispatch_calls",         st.l2_dispatch_calls);
    set_u64("l2_reassign_triggers",      st.l2_reassign_triggers);
    set_u64("l2_reassign_skip_special",  st.l2_reassign_skip_special);
    set_u64("l2_pre2_calls",             st.l2_pre2_calls);
    set_u64("l2_cursor_advances",        st.l2_cursor_advances);
    set_u64("l4_calls_total",            st.l4_calls_total);
    set_u64("l4_diff_seg_pairs",         st.l4_diff_seg_pairs);
    set_u64("l4_skipped_sharp",          st.l4_skipped_sharp);
    set_u64("l4_skipped_backward",       st.l4_skipped_backward);
    set_u64("l4_kept_special",           st.l4_kept_special);
    set_u64("l4_kept_normal",            st.l4_kept_normal);
    set_u64("l2_hairpin_jumps_blocked",  st.l2_hairpin_jumps_blocked);
    set_u64("airborne_skips",            st.airborne_skips);
    set_u64("l6_queue_ticks",            st.l6_queue_ticks);
    set_u64("l6_attack_tracked",         st.l6_attack_tracked);
    set_u64("l6_attack_engaged_ticks",   st.l6_attack_engaged_ticks);
    set_u64("l6_attack_exits_triggered", st.l6_attack_exits_triggered);
    set_u64("l6_move_to_attack_handoffs",st.l6_move_to_attack_handoffs);
    return 1;
}

} // namespace bsc_lua51

extern "C" __declspec(dllexport) int luaopen_bsc_native_shift(lua_State* L) {
    if (!L || !bsc_lua51::bind_host_lua()) return 0;
    bsc_lua51::g_lua.createtable(L, 0, 10);
    auto reg = [&](const char* name, bsc_lua51::CFunction fn) {
        bsc_lua51::g_lua.pushcclosure(L, fn, 0);
        bsc_lua51::g_lua.setfield(L, -2, name);
    };
    reg("version",            &bsc_lua51::l_version);
    reg("profile",            &bsc_lua51::l_profile);
    reg("install",            &bsc_lua51::l_install);
    reg("enable",             &bsc_lua51::l_enable);
    reg("disable",            &bsc_lua51::l_disable);
    reg("uninstall",          &bsc_lua51::l_uninstall);
    reg("get_last_error",     &bsc_lua51::l_get_last_error);
    reg("set_flags",          &bsc_lua51::l_set_flags);
    reg("set_attack_exit_ms", &bsc_lua51::l_set_attack_exit_ms);
    reg("get_stats",          &bsc_lua51::l_get_stats);
    return 1;
}

#ifndef BSC_V4_UNIT_TEST
BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
    } else if (reason == DLL_PROCESS_DETACH) {
        bsc_v4::uninstall_all_hooks();
    }
    return TRUE;
}
#endif
