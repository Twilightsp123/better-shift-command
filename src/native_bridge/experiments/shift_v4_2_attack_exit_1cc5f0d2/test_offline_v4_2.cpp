// Comprehensive offline verification suite for BSC v4.2 (Method 1 + Shift ATTACK -> EXIT MOVE 7.0s).
// 100% standalone, zero game process access.
// Verifies:
//   1. Exact PE header + all 6 prologue byte sequences directly against Warhammer3.exe
//   2. Hook 5 (Method 1 Layer 1/3 bridge — route_eval wedge-skip): straight/45 kept, 90/135/180 & double-wedge skipped,
//      special navmesh (prev/wedge/next) preserved, flag bit 4 toggle
//   3. Hook 1 (Layer 3): unclamped seg_geom (+0x58/+0x64 zeroed on stack copy only), rem_off==0 guard + small rem_off
//      no false gap, siege 90-deg wall-rollback, open-field 90-deg continuation, smooth curve, zero-emit, single-entity
//   4. Hook 2 (Layer 2/3): unified 12m corner-commit + native full reassign (param_2=1) on skipped straight Quad,
//      0/45 deg zero triggers, collinear dedup, double-180, force_flag=1, special navmesh, single-entity, detached filter
//   5. Hook 3 (Layer 2): stuck leader m[0] p25 advance, hairpin-jump guard, detached +0x24C filter, airborne guard
//   6. Hook 4 (Layer 4): straight/45 kept, 90/180 skipped, backward slot skipped, special navmesh kept
//   7. Hook 6 (Shift ATTACK -> EXIT MOVE 7.0s): all 10 anti-pitfall scenarios (chase exclusion, wrong-target exclusion,
//      straggler threshold, single-entity threshold, exact 7000ms trigger & 3-step SC5 teardown order, single AttackOrder
//      no-pop, Attack->Attack no-pop, ranged/siege exclusion, manual RMB cancel, 2nd-charge fresh 0ms clock, dt_ms/flag toggle)
//   8. Hot disable/enable, all 26 telemetry fields, and byte-exact uninstall restoration of all 6 targets
//   9. Multi-threaded hot install/disable/enable/uninstall stress test (10 cycles under 4 concurrent threads)

#define BSC_V4_UNIT_TEST
#include "bsc_shift_fix_v4_2.cpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>
#include <atomic>
#include <utility>

static int g_tests_passed = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "[FAIL] %s (line %d)\n", msg, __LINE__); \
        std::exit(1); \
    } \
    ++g_tests_passed; \
} while (0)

// ============================================================================
// Test 1: Byte-exact verification against Warhammer3.exe on disk
// ============================================================================
static uint32_t rva_to_file_offset(const std::vector<IMAGE_SECTION_HEADER>& secs, uint32_t rva) {
    for (const auto& s : secs) {
        uint32_t sz = (s.Misc.VirtualSize > s.SizeOfRawData) ? s.Misc.VirtualSize : s.SizeOfRawData;
        if (rva >= s.VirtualAddress && rva < s.VirtualAddress + sz) {
            return s.PointerToRawData + (rva - s.VirtualAddress);
        }
    }
    return 0;
}

static void test_exe_bytes() {
    const char* exe_path = std::getenv("BSC_WARHAMMER3_EXE");
    if (!exe_path || !exe_path[0]) exe_path = "D:\\BSC_Research\\target\\Warhammer3.exe";
    std::ifstream f(exe_path, std::ios::binary);
    if (!f.is_open()) {
        std::printf("[SKIP] Test 1: %s not present (set BSC_WARHAMMER3_EXE to verify on-disk bytes).\n", exe_path);
        return;
    }

    IMAGE_DOS_HEADER dos = {};
    f.read(reinterpret_cast<char*>(&dos), sizeof(dos));
    CHECK(dos.e_magic == IMAGE_DOS_SIGNATURE, "MZ magic");

    f.seekg(dos.e_lfanew);
    IMAGE_NT_HEADERS64 nt = {};
    f.read(reinterpret_cast<char*>(&nt), sizeof(nt));
    CHECK(nt.Signature == IMAGE_NT_SIGNATURE, "PE signature");
    CHECK(nt.FileHeader.TimeDateStamp == bsc_v4::EXPECTED_TIMESTAMP, "TimeDateStamp == 0x6B12164D");
    CHECK(nt.OptionalHeader.SizeOfImage == bsc_v4::EXPECTED_SIZE_OF_IMAGE, "SizeOfImage == 0x0FCEF000");

    std::vector<IMAGE_SECTION_HEADER> secs(nt.FileHeader.NumberOfSections);
    f.read(reinterpret_cast<char*>(secs.data()), secs.size() * sizeof(IMAGE_SECTION_HEADER));

    auto check_bytes = [&](const char* name, uintptr_t rva, const uint8_t* exp, size_t len) {
        uint32_t off = rva_to_file_offset(secs, static_cast<uint32_t>(rva));
        CHECK(off != 0, name);
        uint8_t buf[32] = {};
        f.seekg(off);
        f.read(reinterpret_cast<char*>(buf), len);
        CHECK(std::memcmp(buf, exp, len) == 0, name);
    };

    check_bytes("Hook 1 prologue (0x030BCB18)", bsc_v4::RVA_CORRIDOR_SLOT_ENGINE,
                bsc_v4::PROLOGUE_CORRIDOR_SLOT_ENGINE, sizeof(bsc_v4::PROLOGUE_CORRIDOR_SLOT_ENGINE));
    check_bytes("Hook 2 prologue (0x0328F664)", bsc_v4::RVA_GROUP_DISPATCH,
                bsc_v4::PROLOGUE_GROUP_DISPATCH, sizeof(bsc_v4::PROLOGUE_GROUP_DISPATCH));
    check_bytes("Hook 3 prologue (0x032745F4)", bsc_v4::RVA_TASK_PRE2,
                bsc_v4::PROLOGUE_TASK_PRE2, sizeof(bsc_v4::PROLOGUE_TASK_PRE2));
    check_bytes("Hook 4 prologue (0x03272988)", bsc_v4::RVA_SEG_LOOKUP,
                bsc_v4::PROLOGUE_SEG_LOOKUP, sizeof(bsc_v4::PROLOGUE_SEG_LOOKUP));
    check_bytes("Hook 5 prologue (0x02F4B56C)", bsc_v4::RVA_ROUTE_EVAL,
                bsc_v4::PROLOGUE_ROUTE_EVAL, sizeof(bsc_v4::PROLOGUE_ROUTE_EVAL));
    check_bytes("Hook 6 prologue (0x03022EA8)", bsc_v4::RVA_ORDER_QUEUE_TICKER,
                bsc_v4::PROLOGUE_ORDER_QUEUE_TICKER, sizeof(bsc_v4::PROLOGUE_ORDER_QUEUE_TICKER));
    // BuildProfile lookup verification
    {
        const bsc_v4::BuildProfile* p_ok = bsc_v4::find_build_profile(0x6B12164Du, 0x0FCEF000u);
        CHECK(p_ok != nullptr && std::strcmp(p_ok->id, "wh3-1cc5f0d2-ts6B12164D") == 0, "BuildProfile matches 1cc5f0d2");
        CHECK(bsc_v4::find_build_profile(0xDEADBEEFu, 0x0FCEF000u) == nullptr, "BuildProfile rejects unknown timestamp");
        CHECK(bsc_v4::find_build_profile(0x6B12164Du, 0x12345678u) == nullptr, "BuildProfile rejects unknown SizeOfImage");
    }

    std::printf("[PASS] Test 1: PE fingerprint, BuildProfile lookup & all 6 hook prologues match Warhammer3.exe byte-for-byte!\n");
}

// ============================================================================
// Mock CA structures & functions
// ============================================================================
struct MockPlacer {
    void**   vtable;     // +0x00
    int32_t  type;       // +0x08
    uint16_t heading;    // +0x0C
    uint16_t pad0;
    float    exit_x;     // +0x10
    float    exit_z;     // +0x14
    float    entry_x;    // +0x18
    float    entry_z;    // +0x1C
    uint8_t  geom[0x78]; // +0x20..0x97
    float    right_x;    // +0x98
    float    right_z;    // +0x9C
    uint8_t  pad1[8];    // +0xA0..0xA7
    float    width_quad; // +0xA8
    uint8_t  pad2[8];    // +0xAC..0xB3
    float    margin;     // +0xB4
    float    max_width;  // +0xB8
    uint8_t  pad3[0x10]; // +0xBC..0xCB
    float    back_x;     // +0xCC
    float    back_z;     // +0xD0
    uint8_t  pad4[0x0C]; // +0xD4..0xDF
    float    width_wedge;// +0xE0
};
static_assert(offsetof(MockPlacer, entry_x)     == bsc_v4::PLACER_OFF_ENTRY_X,   "MockPlacer");
static_assert(offsetof(MockPlacer, right_x)     == bsc_v4::PLACER_OFF_RIGHT_X,   "MockPlacer");
static_assert(offsetof(MockPlacer, back_x)      == bsc_v4::PLACER_OFF_BACK_X,    "MockPlacer");
static_assert(offsetof(MockPlacer, width_wedge) == bsc_v4::PLACER_OFF_WIDTH_WEDGE, "MockPlacer");

struct MockSlice {
    uint8_t  pad0[0x0C];
    uint32_t count;         // +0x0C
    void**   arr;           // +0x10
    float    anchor_xyz[4]; // +0x18
};

struct MockSlotVec {
    uint8_t  pad0[0x0C];
    uint32_t count;      // +0x0C
    uint8_t* data;       // +0x10
};

struct MockBuilder {
    void**   vtable;       // +0x00
    uint8_t  pad0[0x0C];   // +0x08..0x13
    float    row_sp;       // +0x14
    float    rem_off;      // +0x18
    int32_t  rank_idx;     // +0x1C
    uint8_t  pad1[0x08];   // +0x20..0x27
    MockSlotVec* slot_vec; // +0x28
    int32_t  cols_per_rank;
    float    first_rem_off;
    bool     simulate_zero_emit;
    bool     simulate_wall_hit;
    std::vector<std::pair<float, float>> emitted_centers;
    std::vector<uint8_t> emitted_flags;
    int      fallback_copies;
};
static_assert(offsetof(MockBuilder, slot_vec) == 0x28, "MockBuilder slot_vec");

struct MockSeg {
    uint8_t  pad0[0x08];
    void*    prev;         // +0x08
    void*    next;         // +0x10
    int32_t  seg_type;     // +0x18 (0=Quad, 1/2=Wedge)
    uint8_t  pad1[0x6C];   // +0x1C..0x87
    int32_t  sp_inline;    // +0x88
    uint8_t  pad2[0x08];   // +0x8C..0x93
    int32_t  sp_heap;      // +0x94
    uint8_t  pad3[0x10];   // +0x98..0xA7
    float    tan_x;        // +0xA8
    float    tan_z;        // +0xAC
    uint8_t  pad4[0x0C];   // +0xB0..0xBB
    float    width_bc;     // +0xBC
    uint8_t  pad4b[0x0C];  // +0xC0..0xCB
    float    exit_x;       // +0xCC
    float    exit_z;       // +0xD0
    float    entry_x;      // +0xD4
    float    entry_z;      // +0xD8
    float    back_x;       // +0xDC
    float    back_z;       // +0xE0
    int      order_idx;
};
static_assert(offsetof(MockSeg, seg_type)  == bsc_v4::SEG_OFF_TYPE,          "MockSeg");
static_assert(offsetof(MockSeg, sp_inline) == bsc_v4::SEG_OFF_SP_INLINE_CNT, "MockSeg");
static_assert(offsetof(MockSeg, tan_x)     == bsc_v4::SEG_OFF_EXIT_TANGENT_X,"MockSeg");
static_assert(offsetof(MockSeg, width_bc)  == bsc_v4::SEG_OFF_WIDTH_BC,      "MockSeg");
static_assert(offsetof(MockSeg, exit_x)    == bsc_v4::SEG_OFF_EXIT_X,        "MockSeg");
static_assert(offsetof(MockSeg, back_x)    == bsc_v4::SEG_OFF_BACK_X,        "MockSeg");

struct MockUnitRoot {
    uint8_t  pad0[0x154];
    int32_t  airborne_state; // +0x154
    uint8_t  pad1[0x31A0];   // +0x158..0x32F7
    void*    group;          // +0x32F8
};
static_assert(offsetof(MockUnitRoot, airborne_state) == bsc_v4::ROOT_OFF_AIRBORNE_STATE, "MockUnitRoot");
static_assert(offsetof(MockUnitRoot, group)          == bsc_v4::ROOT_OFF_GROUP,          "MockUnitRoot group");

struct MockRoute {
    uint8_t  pad0[0x50];
    void*    unit_root;    // +0x50
    uint8_t  pad0b[0x50];  // +0x58..0xA7
    float    width_a8;     // +0xA8
    uint8_t  pad1[0x100];
};
static_assert(offsetof(MockRoute, unit_root) == bsc_v4::ROUTE_OFF_UNIT_ROOT, "MockRoute");
static_assert(offsetof(MockRoute, width_a8)  == bsc_v4::ROUTE_OFF_WIDTH_A8,  "MockRoute");

struct MockMember {
    uint8_t  pad0[0x88];
    float    pos_x;        // +0x88
    float    pos_y;        // +0x8C
    float    pos_z;        // +0x90
    uint8_t  pad0b[0x1C];  // +0x94..0xAF
    uint16_t heading_u16;  // +0xB0
    uint8_t  pad1[0x19A];  // +0xB2..0x24B
    uint8_t  detached;     // +0x24C
    uint8_t  pad2[3];
    MockSeg* cur_seg;
    float    cur_t;
};
static_assert(offsetof(MockMember, pos_x)    == bsc_v4::MEMBER_OFF_POS_X,    "MockMember");
static_assert(offsetof(MockMember, pos_z)    == bsc_v4::MEMBER_OFF_POS_Z,    "MockMember");
static_assert(offsetof(MockMember, detached) == bsc_v4::MEMBER_OFF_DETACHED, "MockMember");

struct MockGroup {
    uint8_t  pad0[0x24];
    uint32_t count;          // +0x24
    void**   members;        // +0x28
    uint8_t  pad1[0x9E0];    // +0x30..0xA0F
    void*    unit_root;      // +0xA10
    uint8_t  pad2[0x118];    // +0xA18..0xB2F
    void*    formation;      // +0xB30
    uint8_t  pad3[0x1CC];    // +0xB38..0xD03
    uint32_t cf0_count;      // +0xD04
    bsc_v4::GroupContactEntry* cf0_data; // +0xD08
};
static_assert(offsetof(MockGroup, unit_root) == bsc_v4::GROUP_OFF_UNIT_ROOT, "MockGroup");
static_assert(offsetof(MockGroup, formation) == bsc_v4::GROUP_OFF_FORMATION, "MockGroup");
static_assert(offsetof(MockGroup, cf0_count) == bsc_v4::GROUP_OFF_CF0_COUNT, "MockGroup cf0_count");
static_assert(offsetof(MockGroup, cf0_data)  == bsc_v4::GROUP_OFF_CF0_DATA,  "MockGroup cf0_data");

struct MockArena {
    uint8_t pad0[0x200];
    struct Rec { void* task; uint64_t sz; } recs[4]; // +0x200..0x23F
    uint32_t task_count;                             // +0x240
};
static_assert(offsetof(MockArena, recs)       == bsc_v4::ARENA_OFF_TASK_RECS,  "MockArena recs");
static_assert(offsetof(MockArena, task_count) == bsc_v4::ARENA_OFF_TASK_COUNT, "MockArena count");

struct MockOrderSlot {
    uint8_t raw[bsc_v4::QUEUE_SLOT_STRIDE];
};

struct MockQueueCtx {
    void*         unit_root;       // +0x00
    void*         arena;           // +0x08
    MockOrderSlot slots[bsc_v4::QUEUE_CAPACITY]; // +0x10..0x2D0F
    uint32_t      q_count;         // +0x2D10
    uint32_t      q_head;          // +0x2D14
    uint32_t      q_tail;          // +0x2D18
    uint16_t      new_order_flags; // +0x2D1C
    uint16_t      pad_end;         // +0x2D1E
};
static_assert(offsetof(MockQueueCtx, slots)           == bsc_v4::QUEUE_OFF_SLOTS,         "MockQueueCtx slots");
static_assert(offsetof(MockQueueCtx, q_count)         == bsc_v4::QUEUE_OFF_COUNT,         "MockQueueCtx count");
static_assert(offsetof(MockQueueCtx, q_head)          == bsc_v4::QUEUE_OFF_HEAD,          "MockQueueCtx head");
static_assert(offsetof(MockQueueCtx, new_order_flags) == bsc_v4::QUEUE_OFF_NEW_ORDER_FLG, "MockQueueCtx flags");

struct MockTask {
    uint8_t             pad0[0x08];
    void*               group;      // +0x08
    uint8_t             pad1[0x20]; // +0x10..0x2F
    void*               route;      // +0x30
    uint8_t             pad2[0x10]; // +0x38..0x47
    uint32_t            move_mode;  // +0x48
    uint8_t             pad3[0x14]; // +0x4C..0x5F
    bsc_v4::RouteCursor cursor;     // +0x60..0x77
    uint8_t             at_end;     // +0x78
};
static_assert(offsetof(MockTask, cursor) == bsc_v4::TASK_OFF_CURSOR, "MockTask");
static_assert(offsetof(MockTask, at_end) == bsc_v4::TASK_OFF_AT_END, "MockTask");

static int g_placer_first_calls = 0;
static int g_placer_next_calls  = 0;
static std::atomic<int> g_orig_l3_calls{0};
static int g_orig_l2d_calls = 0;
static uint8_t g_last_dispatch_force = 0;
static int g_orig_l2p_calls = 0;
static int g_mock_reassign_calls = 0;
static int g_mock_slice_frees = 0;
static int g_fake_slice_token = 0x5678;
static void* g_last_route_eval_seg = nullptr;
static float g_last_route_eval_t   = -1.0f;

static void mock_push_slots(MockBuilder* mb, int take, uint8_t valid_byte) {
    if (!mb->slot_vec || !mb->slot_vec->data) return;
    for (int i = 0; i < take; ++i) {
        uint32_t idx = mb->slot_vec->count++;
        uint8_t* s = mb->slot_vec->data + static_cast<size_t>(idx) * 0x30;
        std::memset(s, 0, 0x30);
        s[0x20] = valid_byte;
    }
}

static int __fastcall mock_placer_first(void* pl, void* sl, float* anc, int rem, void** bld) {
    (void)pl; (void)sl; (void)anc;
    ++g_placer_first_calls;
    auto* mb = reinterpret_cast<MockBuilder*>(bld);
    int take = (rem < mb->cols_per_rank) ? rem : mb->cols_per_rank;
    mock_push_slots(mb, take, 1);
    mb->rem_off = mb->first_rem_off;
    mb->rank_idx += 1;
    return rem - take;
}

static int __fastcall mock_placer_next(void* pl, void* sl, int rem, void** bld) {
    (void)pl; (void)sl;
    ++g_placer_next_calls;
    auto* mb = reinterpret_cast<MockBuilder*>(bld);
    int take = (rem < mb->cols_per_rank) ? rem : mb->cols_per_rank;
    mock_push_slots(mb, take, 1);
    mb->rank_idx += 1;
    return rem - take;
}

static int __fastcall mock_builder_emit(void** bld, bsc_v4::RankEmitDesc* desc) {
    auto* mb = reinterpret_cast<MockBuilder*>(bld);
    if (mb->simulate_zero_emit) return desc->rem_soldiers;
    if (desc->seg_geom) {
        const auto* sg = reinterpret_cast<const uint8_t*>(desc->seg_geom);
        CHECK(*reinterpret_cast<const uint32_t*>(sg + 0x58) == 0, "unclamped seg_geom +0x58 == 0");
        CHECK(*reinterpret_cast<const int32_t*>(sg + 0x64) == 0,  "unclamped seg_geom +0x64 == 0");
    }
    mb->emitted_centers.push_back({desc->center_x, desc->center_z});
    mb->emitted_flags.push_back(desc->flag_90);
    int take = (desc->rem_soldiers < mb->cols_per_rank) ? desc->rem_soldiers : mb->cols_per_rank;
    mock_push_slots(mb, take, mb->simulate_wall_hit ? 0 : 1);
    return desc->rem_soldiers - take;
}

static void __fastcall mock_builder_fallback(void** bld) {
    reinterpret_cast<MockBuilder*>(bld)->fallback_copies++;
}

static float* __fastcall mock_resolve_pos(void* pos_rec, float* out4) {
    auto* p = reinterpret_cast<const float*>(pos_rec);
    out4[0] = p[0]; out4[1] = p[1]; out4[2] = p[2]; out4[3] = 0.0f;
    return out4;
}

__attribute__((noinline)) static void __fastcall dummy_l3_target(void* sl, int rem, void** bld) {
    volatile int x = rem;
    (void)sl; (void)bld; (void)x;
    g_orig_l3_calls.fetch_add(1, std::memory_order_relaxed);
}
__attribute__((noinline)) static void __fastcall dummy_l2d_target(void* task, uint8_t force) {
    volatile uint8_t f = force;
    (void)task;
    g_last_dispatch_force = f;
    g_orig_l2d_calls += 1;
}
static bool g_l2p_sim_vanilla_leader_jump = false;
static void* g_l2p_vanilla_jump_seg = nullptr;
static float g_l2p_vanilla_jump_t   = 0.0f;

__attribute__((noinline)) static void __fastcall dummy_l2p_target(void* task) {
    volatile uintptr_t p = reinterpret_cast<uintptr_t>(task);
    (void)p;
    if (g_l2p_sim_vanilla_leader_jump && task && g_l2p_vanilla_jump_seg) {
        auto* t = reinterpret_cast<MockTask*>(task);
        t->cursor.seg = g_l2p_vanilla_jump_seg;
        t->cursor.t   = g_l2p_vanilla_jump_t;
    }
    g_orig_l2p_calls += 1;
}
__attribute__((noinline)) static void* __fastcall dummy_l4_target(uint64_t rcx, const float* pt, void* seg) {
    volatile uint64_t v = rcx;
    (void)v; (void)pt;
    return seg;
}
__attribute__((noinline)) static void* __fastcall dummy_l1_route_eval_target(void* route, bsc_v4::RouteCursor* cur) {
    volatile uintptr_t r = reinterpret_cast<uintptr_t>(route);
    (void)r;
    if (cur) {
        g_last_route_eval_seg = cur->seg;
        g_last_route_eval_t   = cur->t;
    }
    return &g_fake_slice_token;
}

// Hook 6 mock state & helpers
static constexpr uintptr_t MOCK_VT_ATTACK_ORDER    = 0x10001000u;
static constexpr uintptr_t MOCK_VT_MOVE_ORDER      = 0x10002000u;
static constexpr uintptr_t MOCK_VT_MELEE_SHORTTASK = 0x10003000u;
static constexpr uintptr_t MOCK_VT_RANGED_TASK     = 0x10004000u;
static uint32_t g_mock_tick_ms = 100u;
static std::atomic<int> g_orig_l6_calls{0};
static int g_mock_l6_pops = 0;
static int g_teardown_seq = 0;
static int g_arena_clear_seq = 0;
static int g_group_stop_seq  = 0;
static int g_member_stop_seq = 0;

static void __fastcall mock_arena_clear(void* arena, uint32_t keep_count) {
    CHECK(keep_count == 0u, "Hook 6: arena_clear keep_count == 0");
    if (arena) {
        reinterpret_cast<MockArena*>(arena)->task_count = 0u;
    }
    g_arena_clear_seq = ++g_teardown_seq;
}
static void __fastcall mock_group_stop_reset(void* group) {
    CHECK(group != nullptr, "Hook 6: group_stop_reset group != nullptr");
    g_group_stop_seq = ++g_teardown_seq;
}
static void __fastcall mock_group_member_stop(void* group, uint8_t p2) {
    CHECK(group != nullptr && p2 == 0u, "Hook 6: group_member_stop(grp, 0)");
    g_member_stop_seq = ++g_teardown_seq;
}

// Simulates CA's native 0x143022EA8 queue ticker popping completed head slot
__attribute__((noinline)) static void __fastcall dummy_l6_queue_ticker_target(void* queue_ctx) {
    volatile uintptr_t p = reinterpret_cast<uintptr_t>(queue_ctx);
    (void)p;
    g_orig_l6_calls.fetch_add(1, std::memory_order_relaxed);
    if (!queue_ctx) return;
    auto* q = reinterpret_cast<MockQueueCtx*>(queue_ctx);
    if (q->q_count > 0 && q->q_head < bsc_v4::QUEUE_CAPACITY) {
        uint8_t* slot = q->slots[q->q_head].raw;
        if (slot[bsc_v4::SLOT_OFF_VALID] == 1 && slot[bsc_v4::SLOT_OFF_IS_COMPLETE] != 0) {
            slot[bsc_v4::SLOT_OFF_VALID]   = 0;
            slot[bsc_v4::SLOT_OFF_STARTED] = 0;
            q->q_head = (q->q_head + 1u) % bsc_v4::QUEUE_CAPACITY;
            q->q_count -= 1u;
            ++g_mock_l6_pops;
        }
    }
    q->new_order_flags = 0u; // faithful mirror of real 0x143022EA8 line 41
}

static void setup_slot_attack(MockQueueCtx& q, uint32_t idx, uint32_t serial, void* target_root, void* bldg_target, bool started) {
    uint8_t* s = q.slots[idx].raw;
    std::memset(s, 0, bsc_v4::QUEUE_SLOT_STRIDE);
    uint8_t* ord = s + bsc_v4::SLOT_OFF_ORDER;
    *reinterpret_cast<uintptr_t*>(ord)                                = MOCK_VT_ATTACK_ORDER;
    *reinterpret_cast<uint32_t*>(ord + bsc_v4::ORDER_OFF_SERIAL)      = serial;
    *reinterpret_cast<void**>(ord + bsc_v4::ORDER_OFF_ATTACK_TARGET)  = target_root;
    *reinterpret_cast<void**>(ord + bsc_v4::ORDER_OFF_ATTACK_BLDG)    = bldg_target;
    s[bsc_v4::SLOT_OFF_IS_COMPLETE] = 0;
    s[bsc_v4::SLOT_OFF_VALID]       = 1;
    s[bsc_v4::SLOT_OFF_STARTED]     = started ? 1 : 0;
}

static void setup_slot_move(MockQueueCtx& q, uint32_t idx, uint32_t serial, bool started,
                            float dest_x = 0.0f, float dest_y = 0.0f, float dest_z = 0.0f, uint32_t active_ticks = 0u) {
    uint8_t* s = q.slots[idx].raw;
    std::memset(s, 0, bsc_v4::QUEUE_SLOT_STRIDE);
    uint8_t* ord = s + bsc_v4::SLOT_OFF_ORDER;
    *reinterpret_cast<uintptr_t*>(ord)                              = MOCK_VT_MOVE_ORDER;
    *reinterpret_cast<uint32_t*>(ord + bsc_v4::ORDER_OFF_SERIAL)    = serial;
    *reinterpret_cast<float*>(ord + bsc_v4::ORDER_OFF_MOVE_POS_REC + 0) = dest_x;
    *reinterpret_cast<float*>(ord + bsc_v4::ORDER_OFF_MOVE_POS_REC + 4) = dest_y;
    *reinterpret_cast<float*>(ord + bsc_v4::ORDER_OFF_MOVE_POS_REC + 8) = dest_z;
    *reinterpret_cast<uint32_t*>(s + bsc_v4::SLOT_OFF_ACTIVE_TICKS) = active_ticks;
    s[bsc_v4::SLOT_OFF_IS_COMPLETE] = 0;
    s[bsc_v4::SLOT_OFF_VALID]       = 1;
    s[bsc_v4::SLOT_OFF_STARTED]     = started ? 1 : 0;
}

static float __fastcall mock_get_speed(void*, uint32_t, uint32_t) { return 7.0f; }
static float* __fastcall mock_lookahead(void*, float* out, float spd) { out[0] = spd * 3.0f; out[1] = 3.0f; return out; }
static uint8_t __fastcall mock_is_complete(void*) { return 1; }
static void __fastcall mock_slice_free(void* sl) { CHECK(sl == &g_fake_slice_token, "slice_free token"); ++g_mock_slice_frees; }
static void __fastcall mock_slot_reassign(void*, void*, void* sl, uint8_t full) {
    CHECK(sl == &g_fake_slice_token, "reassign slice");
    CHECK(full == 1, "reassign must pass param_2=1 (full uncrossing)");
    ++g_mock_reassign_calls;
}
static void __fastcall mock_project_member(bsc_v4::RouteCursor* cur, void* mem, uint8_t) {
    auto* m = reinterpret_cast<MockMember*>(mem);
    if (m->cur_seg) {
        auto* cs = reinterpret_cast<MockSeg*>(cur->seg);
        if (m->cur_seg->order_idx > cs->order_idx ||
            (m->cur_seg->order_idx == cs->order_idx && m->cur_t > cur->t)) {
            cur->seg = m->cur_seg;
            cur->t   = m->cur_t;
        }
    }
}
static uint8_t __fastcall mock_cursor_cmp(const bsc_v4::RouteCursor* a, const bsc_v4::RouteCursor* b) {
    auto* sa = reinterpret_cast<const MockSeg*>(a->seg);
    auto* sb = reinterpret_cast<const MockSeg*>(b->seg);
    if (sa->order_idx != sb->order_idx) return sa->order_idx < sb->order_idx ? 1 : 0;
    return (a->t < b->t) ? 1 : 0;
}

static uint8_t* make_rwx_stub(void* real_fn) {
    auto* mem = reinterpret_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    std::memset(mem, 0x90, 18);
    bsc_v4::write_abs_jmp14(mem + 18, reinterpret_cast<uintptr_t>(real_fn));
    FlushInstructionCache(GetCurrentProcess(), mem, 64);
    return mem;
}

static void init_seg(MockSeg& s, int idx, int seg_type, float sx, float sz, float ex, float ez, MockSeg* prev) {
    std::memset(&s, 0, sizeof(s));
    s.order_idx = idx;
    s.seg_type  = seg_type;
    s.entry_x = sx; s.entry_z = sz;
    s.exit_x  = ex; s.exit_z  = ez;
    s.prev = prev;
    if (prev) prev->next = &s;
    float dx = ex - sx, dz = ez - sz;
    float l = std::sqrt(dx * dx + dz * dz);
    float fx = (l > 1e-4f) ? (dx / l) : 0.0f;
    float fz = (l > 1e-4f) ? (dz / l) : 1.0f;
    s.back_x = -fx; s.back_z = -fz;
    s.tan_x  =  fz; s.tan_z  = -fx;
    s.width_bc = 1.0f;
}

static void test_all_hooks() {
    uint8_t* s_l3  = make_rwx_stub(reinterpret_cast<void*>(&dummy_l3_target));
    uint8_t* s_l2d = make_rwx_stub(reinterpret_cast<void*>(&dummy_l2d_target));
    uint8_t* s_l2p = make_rwx_stub(reinterpret_cast<void*>(&dummy_l2p_target));
    uint8_t* s_l4  = make_rwx_stub(reinterpret_cast<void*>(&dummy_l4_target));
    uint8_t* s_l1  = make_rwx_stub(reinterpret_cast<void*>(&dummy_l1_route_eval_target));
    uint8_t* s_l6  = make_rwx_stub(reinterpret_cast<void*>(&dummy_l6_queue_ticker_target));

    uint8_t snap_l3[15], snap_l2d[18], snap_l2p[17], snap_l4[16], snap_l1[16], snap_l6[15];
    std::memcpy(snap_l3,  s_l3,  15);
    std::memcpy(snap_l2d, s_l2d, 18);
    std::memcpy(snap_l2p, s_l2p, 17);
    std::memcpy(snap_l4,  s_l4,  16);
    std::memcpy(snap_l1,  s_l1,  16);
    std::memcpy(snap_l6,  s_l6,  15);

    bsc_v4::NativeApis apis;
    apis.resolve_world_pos      = &mock_resolve_pos;
    apis.get_group_speed        = &mock_get_speed;
    apis.lookahead_radius       = &mock_lookahead;
    apis.route_is_complete      = &mock_is_complete;
    apis.slice_free             = &mock_slice_free;
    apis.slot_reassign          = &mock_slot_reassign;
    apis.route_project_member   = &mock_project_member;
    apis.cursor_cmp             = &mock_cursor_cmp;
    apis.heading_table          = nullptr;
    apis.arena_clear            = &mock_arena_clear;
    apis.group_stop_reset       = &mock_group_stop_reset;
    apis.group_member_stop      = &mock_group_member_stop;
    apis.global_tick_ms         = &g_mock_tick_ms;
    apis.vtable_attack_order    = MOCK_VT_ATTACK_ORDER;
    apis.vtable_move_order      = MOCK_VT_MOVE_ORDER;
    apis.vtable_melee_shorttask = MOCK_VT_MELEE_SHORTTASK;

    int rc = bsc_v4::install_hooks_custom(
        0,
        s_l3,  snap_l3,  15,
        s_l2d, snap_l2d, 18,
        s_l2p, snap_l2p, 17,
        s_l4,  snap_l4,  16,
        s_l1,  snap_l1,  16,
        s_l6,  snap_l6,  15,
        apis
    );
    CHECK(rc == 0, "install_hooks_custom (6 hooks) rc == 0");

    auto call_l3  = reinterpret_cast<bsc_v4::CorridorSlotEngineFn>(s_l3);
    auto call_l2d = reinterpret_cast<bsc_v4::GroupDispatchFn>(s_l2d);
    auto call_l2p = reinterpret_cast<bsc_v4::TaskPre2Fn>(s_l2p);
    auto call_l1  = reinterpret_cast<bsc_v4::RouteEvalFn>(s_l1);
    auto call_l6  = reinterpret_cast<bsc_v4::OrderQueueTickerFn>(s_l6);

    // ---- TEST 2: Hook 5 (Method 1 Layer 1/3 Bridge: route_eval >70 deg Wedge-Skip + 0.35x Carry-Forward) ----
    {
        MockRoute rt = {}; rt.width_a8 = 0.5f;
        MockSeg q0, w45, q45, w90, q90, w135, q135, w180a, w180b, q180;
        init_seg(q0,    0, 0,   0,  0,   0, 50, nullptr); // North (0, +1), len=50
        init_seg(w45,   1, 1,   0, 50,  10, 60, &q0);     // 45-deg wedge
        init_seg(q45,   2, 0,  10, 60,  45, 95, &w45);    // NE (+45 deg from q0, dot=+0.707 >= 0.35)
        init_seg(w90,   3, 1,  45, 95,  65, 95, &q45);    // 90-deg wedge (len=20m; q45 NE -> q90 SE, dot=0.0 < 0.35!)
        init_seg(q90,   4, 0,  65, 95, 100, 60, &w90);    // SE (len=49.5m)
        init_seg(w135,  5, 1, 100, 60, 100, 90, &q90);    // 135-deg wedge (len=30m; SE -> North, dot=-0.707 < 0.35!)
        init_seg(q135,  6, 0, 100, 90, 100,140, &w135);   // North (len=50m)
        init_seg(w180a, 7, 1, 100,140, 120,140, &q135);   // Double wedge part 1 (len=20m)
        init_seg(w180b, 8, 2, 120,140, 120,120, &w180a);  // Double wedge part 2 (len=20m)
        init_seg(q180,  9, 0, 120,120, 120, 70, &w180b);  // South (len=50m; 180 deg from q135, dot=-1.0)

        // (a) Straight Quad -> untouched
        bsc_v4::RouteCursor c = { &rt, &q0, 0.5f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &q0 && std::fabs(c.t - 0.5f) < 1e-5f, "Hook 5: straight Quad untouched");

        // (b) Gentle 45-deg wedge -> kept (smooth native wheeling, dot=+0.707 >= 0.35)
        c = { &rt, &w45, 0.4f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &w45 && std::fabs(c.t - 0.4f) < 1e-5f, "Hook 5: 45-deg wedge kept");
        CHECK(!bsc_v4::is_sharp_wedge_seg(&w45), "is_sharp_wedge_seg(w45) == false");

        // (c) Audit Fix #1: 90-deg zero-radius wedge (dot=0.0 < 0.35) -> SKIPPED onto q90 with 0.35x carry-forward!
        //     w90 len=20m, t=0.5 -> passed=10m -> carry=3.5m -> q90 len=49.497m -> t = 3.5 / 49.497 = 0.0707
        c = { &rt, &w90, 0.5f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &q90 && std::fabs(c.t - (3.5f / std::sqrt(35.0f*35.0f*2.0f))) < 1e-3f,
              "Hook 5: 90-deg wedge skipped onto q90 with exact 0.35x carry-forward");
        CHECK(bsc_v4::is_sharp_wedge_seg(&w90), "is_sharp_wedge_seg(w90) == true");

        // (d) Audit Fix #2: 135-deg wedge carry-forward: len=30m, t=0.5 -> passed=15m -> carry=5.25m on 50m q135 -> t=0.105!
        c = { &rt, &w135, 0.5f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &q135 && std::fabs(c.t - 0.105f) < 1e-3f,
              "Hook 5: 135-deg wedge skipped onto q135 with exact 0.35x carry-forward (0.105)");
        CHECK(g_last_route_eval_seg == &q135, "Hook 5: orig route_eval received skipped q135");

        // (e) 180-deg double-consecutive wedge carry-forward:
        //     w180a len=20, t=0.0 -> passed=0 -> clamped min 0.25m on 50m q180 -> t=0.005
        //     w180b len=20, t=0.5 -> passed=20+10=30m -> carry=10.5m on 50m q180 -> t=0.21
        c = { &rt, &w180a, 0.0f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &q180 && std::fabs(c.t - 0.005f) < 1e-3f, "Hook 5: 180-deg double wedge[0] min 0.25m carry");
        c = { &rt, &w180b, 0.5f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &q180 && std::fabs(c.t - 0.21f) < 1e-3f, "Hook 5: 180-deg double wedge[1] cumulative carry (0.21)");

        // (f) Special navmesh guard (prev_q, wedge, OR next_q has special navmesh) -> NEVER skipped!
        q135.sp_inline = 1;
        c = { &rt, &w180a, 0.2f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &w180a && !bsc_v4::is_sharp_wedge_seg(&w180a), "Hook 5: special navmesh on prev_q preserved");
        q135.sp_inline = 0;

        w180a.sp_heap = 1;
        c = { &rt, &w180a, 0.2f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &w180a, "Hook 5: special navmesh on wedge preserved");
        w180a.sp_heap = 0;

        q180.sp_inline = 2;
        c = { &rt, &w180a, 0.2f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &w180a, "Hook 5: special navmesh on next_q preserved");
        q180.sp_inline = 0;

        // (g) Flag bit 4 toggle disables wedge-skip cleanly (keep bits 5 & 6 set!)
        bsc_v4_set_flags(0x6Fu);
        c = { &rt, &w180a, 0.2f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &w180a, "Hook 5: bit-4 flag disables wedge-skip");
        bsc_v4_set_flags(0x7Fu);

        std::printf("[PASS] Test 2: Hook 5 (Method 1 >70-deg Wedge-Skip + 0.35x Carry-Forward) verified!\n");
    }

    // ---- TEST 3: Hook 1 (Layer 3 Anti-Fold + Unclamped + rem_off Guard + Siege Rollback) ----
    {
        void* pl_vt[16] = {};
        pl_vt[0x30 / 8] = reinterpret_cast<void*>(&mock_placer_next);
        pl_vt[0x38 / 8] = reinterpret_cast<void*>(&mock_placer_first);
        void* bld_vt[16] = {};
        bld_vt[0]        = reinterpret_cast<void*>(&mock_builder_emit);
        bld_vt[0x20 / 8] = reinterpret_cast<void*>(&mock_builder_fallback);

        MockPlacer pl0 = {}, pl1 = {};
        pl0.vtable = pl_vt; pl0.type = 0; pl0.entry_x = 0.0f; pl0.entry_z = 50.0f;
        pl0.right_x = -1.0f; pl0.right_z = 0.0f; pl0.width_quad = 24.0f; pl0.max_width = 30.0f;
        pl0.back_x = 0.0f; pl0.back_z = 1.0f;
        *reinterpret_cast<uint32_t*>(pl0.geom + 0x58) = 4;
        *reinterpret_cast<int32_t*>(pl0.geom + 0x64)  = 3;

        pl1.vtable = pl_vt; pl1.type = 0; pl1.entry_x = 0.0f; pl1.entry_z = 10.0f;
        pl1.right_x = 1.0f; pl1.right_z = 0.0f; pl1.width_quad = 24.0f; pl1.max_width = 30.0f;
        pl1.back_x = 0.0f; pl1.back_z = -1.0f;

        void* arr[2] = { &pl0, &pl1 };
        MockSlice sl = {};
        sl.count = 2; sl.arr = arr; sl.anchor_xyz[0] = 0.0f; sl.anchor_xyz[2] = 45.0f;

        std::vector<uint8_t> slot_buf(256 * 0x30, 0);
        MockSlotVec sv = {};
        sv.data = slot_buf.data();

        MockBuilder mb = {};
        mb.vtable = bld_vt; mb.row_sp = 2.5f; mb.cols_per_rank = 12; mb.first_rem_off = 0.5f; mb.slot_vec = &sv;

        g_placer_first_calls = 0; g_placer_next_calls = 0;
        call_l3(&sl, 48, reinterpret_cast<void**>(&mb));

        CHECK(g_placer_first_calls == 1 && g_placer_next_calls == 0, "L3 cuts folded pl1");
        CHECK(mb.emitted_centers.size() == 3 && sv.count == 48 && mb.fallback_copies == 0, "L3 emits 3 clean ranks");
        CHECK(std::fabs(mb.emitted_centers[0].second - 50.5f) < 1e-3f, "rank 1 z = entry + rem_off");
        CHECK(std::fabs(mb.emitted_centers[1].second - 53.0f) < 1e-3f, "rank 2 z = +row_sp");
        CHECK(std::fabs(mb.emitted_centers[2].second - 55.5f) < 1e-3f, "rank 3 z = +2*row_sp");
        CHECK(*reinterpret_cast<const uint32_t*>(pl0.geom + 0x58) == 4, "L3 did NOT mutate original pl0.geom");

        // Exact rem_off == 0.0f edge case (anchor == entry_pt): must place Rank 1 at entry + row_sp = 52.5!
        sv.count = 0; mb.rank_idx = 0; mb.emitted_centers.clear(); mb.first_rem_off = 0.0f;
        call_l3(&sl, 24, reinterpret_cast<void**>(&mb));
        CHECK(mb.emitted_centers.size() == 1 && std::fabs(mb.emitted_centers[0].second - 52.5f) < 1e-3f,
              "L3 rem_off==0 guard places Rank 1 at entry + row_sp (no overlap!)");

        // Small non-zero rem_off = 0.01f: must place Rank 1 at entry + 0.01 (NO false 2x gap!)
        sv.count = 0; mb.rank_idx = 0; mb.emitted_centers.clear(); mb.first_rem_off = 0.01f;
        call_l3(&sl, 24, reinterpret_cast<void**>(&mb));
        CHECK(mb.emitted_centers.size() == 1 && std::fabs(mb.emitted_centers[0].second - 50.01f) < 1e-3f,
              "L3 small non-zero rem_off=0.01 preserved accurately");
        mb.first_rem_off = 0.5f;

        // Siege 90-deg walled street rollback
        pl1.back_x = 1.0f; pl1.back_z = 0.0f;
        sv.count = 0; mb.rank_idx = 0; mb.emitted_centers.clear(); mb.simulate_wall_hit = true;
        g_placer_next_calls = 0;
        call_l3(&sl, 24, reinterpret_cast<void**>(&mb));
        CHECK(g_placer_next_calls == 1 && sv.count == 24 && slot_buf[12 * 0x30 + 0x20] == 1,
              "L3 siege 90-deg wall-rollback walks street pl1");

        // Open-field 90-deg keeps clean parallel ranks
        sv.count = 0; mb.rank_idx = 0; mb.emitted_centers.clear(); mb.simulate_wall_hit = false;
        g_placer_next_calls = 0;
        call_l3(&sl, 24, reinterpret_cast<void**>(&mb));
        CHECK(g_placer_next_calls == 0 && mb.emitted_centers.size() == 1, "L3 open-field 90-deg extrapolates cleanly");

        // Smooth 45-deg gentle curve preserved (dot=0.707 >= 0.35 -> 0..45 deg 100% untouched!)
        pl1.back_x = 0.7071f; pl1.back_z = 0.7071f;
        sv.count = 0; mb.rank_idx = 0; mb.emitted_centers.clear(); g_placer_next_calls = 0;
        call_l3(&sl, 24, reinterpret_cast<void**>(&mb));
        CHECK(g_placer_next_calls == 1 && mb.emitted_centers.empty(), "L3 preserves gentle 45-deg curve (dot>=0.35)");

        // Audit Fix #3: Backtracking from Quad pl0 into a WedgePlacer pl_w (dot=+0.707) followed by reversed Quad pl_prev (dot=-1.0):
        // Hook 1 looks through pl_w to pl_prev and CUTS pl_w so ranks never fold into the sharp wedge!
        MockPlacer pl_w = pl1; pl_w.type = 1; pl_w.back_x = 0.7071f; pl_w.back_z = 0.7071f;
        MockPlacer pl_prev = pl1; pl_prev.type = 0; pl_prev.back_x = 0.0f; pl_prev.back_z = -1.0f;
        void* arr3[3] = { &pl0, &pl_w, &pl_prev };
        MockSlice sl3 = sl; sl3.count = 3; sl3.arr = arr3;
        sv.count = 0; mb.rank_idx = 0; mb.emitted_centers.clear(); g_placer_next_calls = 0;
        call_l3(&sl3, 24, reinterpret_cast<void**>(&mb));
        CHECK(g_placer_next_calls == 0 && mb.emitted_centers.size() == 1,
              "Audit Fix #3: L3 looks through WedgePlacer to reversed prev Quad and cuts before entering wedge!");

        // Zero-emit safety guard & single-entity passthrough
        pl1.back_x = 0.0f; pl1.back_z = -1.0f;
        sv.count = 0; mb.simulate_zero_emit = true; mb.fallback_copies = 0;
        call_l3(&sl, 24, reinterpret_cast<void**>(&mb));
        CHECK(mb.fallback_copies == 12, "L3 zero-emit guard falls back cleanly");
        g_orig_l3_calls.store(0);
        call_l3(&sl, 1, reinterpret_cast<void**>(&mb));
        CHECK(g_orig_l3_calls.load() == 1, "L3 skips single-entity");

        std::printf("[PASS] Test 3: Hook 1 (Layer 3 Unclamped Anti-Fold + rem_off Guard + Siege Rollback) verified!\n");
    }

    // ---- TEST 4: Hook 2 (Integrated Wedge-Skip + Native Full Reassign) ----
    {
        MockSeg s0, s1_gentle, w_hairpin, s2_sharp, s3_collinear, s4_return2;
        init_seg(s0,           0, 0,  0,  0,  0, 50, nullptr);       // North
        init_seg(s1_gentle,    1, 0,  0, 50, 20, 70, &s0);           // NE (+45 deg)
        init_seg(w_hairpin,    2, 1, 20, 70, 21, 70, &s1_gentle);    // 135-deg zero-radius hinge wedge!
        init_seg(s2_sharp,     3, 0, 21, 70, 21, 20, &w_hairpin);    // South (dot with s1_gentle = -0.707 < -0.15!)
        init_seg(s3_collinear, 4, 0, 21, 20, 21,-30, &s2_sharp);     // South (collinear)
        init_seg(s4_return2,   5, 0, 21,-30, 21, 20, &s3_collinear); // North (2nd 180!)

        MockMember mems_buf[8] = {};
        void* mem_ptrs[8];
        for (int i = 0; i < 8; ++i) { mems_buf[i].heading_u16 = 0; mem_ptrs[i] = &mems_buf[i]; }
        int fake_form = 1;
        MockRoute fake_route = {}; fake_route.width_a8 = 0.5f;
        MockGroup grp = {}; grp.count = 8; grp.members = mem_ptrs; grp.formation = &fake_form;
        MockTask tsk = {}; tsk.group = &grp; tsk.route = &fake_route;

        // (a) Straight march -> 0 triggers
        tsk.cursor = { &fake_route, &s0, 0.2f, 0 };
        g_mock_reassign_calls = 0; g_mock_slice_frees = 0;
        call_l2d(&tsk, 0);
        CHECK(g_mock_reassign_calls == 0 && g_last_dispatch_force == 0, "Hook 2: 0 deg straight -> 0 triggers");

        // (b) 45 deg gentle -> 0 triggers
        tsk.cursor = { &fake_route, &s0, 0.8f, 0 };
        call_l2d(&tsk, 0);
        CHECK(g_mock_reassign_calls == 0, "Hook 2: 45 deg gentle -> 0 triggers");

        // (c) v4.1 Unified Corner-Commit State Machine:
        //     s1_gentle len = 28.28m; at t=0.27 (~20.6m left > 12m commit dist), lookahead=21m crosses w_hairpin:
        //     Hook 2 MUST hold lookahead at corner (s1_gentle, t=1.0) and NOT prematurely trigger slot_reassign!
        tsk.cursor = { &fake_route, &s1_gentle, 0.27f, 0 };
        g_last_route_eval_seg = nullptr;
        call_l2d(&tsk, 0);
        CHECK(g_mock_reassign_calls == 0 && g_last_dispatch_force == 0,
              "Hook 2 v4.1: >12m before sharp corner holds at corner (no premature reassign)");
        CHECK(tsk.cursor.seg == &s1_gentle && std::fabs(tsk.cursor.t - 0.27f) < 1e-4f,
              "Hook 2 v4.1: >12m before corner leaves task->cursor untouched");

        // (c2) Once within <= 12m of corner (t=0.65 -> rem=9.9m <= 12m):
        //     Hook 2 IMMEDIATELY commits task->cursor to (s2_sharp, 0.0f), skips w_hairpin,
        //     evaluates slot_reassign(param_2=1) 21m down s2_sharp (t=21/50=0.42), and upgrades force_flag=1!
        tsk.cursor = { &fake_route, &s1_gentle, 0.65f, 0 };
        g_last_route_eval_seg = nullptr;
        g_last_route_eval_t   = -1.0f;
        call_l2d(&tsk, 0);
        CHECK(g_mock_reassign_calls == 1 && g_mock_slice_frees == 1, "Hook 2 v4.1: <=12m commits sharp turn ONCE");
        CHECK(tsk.cursor.seg == &s2_sharp && std::fabs(tsk.cursor.t - 0.0f) < 1e-4f,
              "Hook 2 v4.1: advances task->cursor directly onto (s2_sharp, 0.0f) -> zero corner stall!");
        CHECK(g_last_route_eval_seg == &s2_sharp && std::fabs(g_last_route_eval_t - 0.42f) < 1e-2f,
              "Hook 2 v4.1: slot_reassign evaluated 21m down s2_sharp (no officer wait!)");
        CHECK(g_last_dispatch_force == 1, "Hook 2 v4.1: upgrades force_flag=1");

        // (d) Same segment & collinear split -> deduped
        call_l2d(&tsk, 0);
        CHECK(g_mock_reassign_calls == 1 && g_last_dispatch_force == 0, "Hook 2: same seg deduped");
        tsk.cursor = { &fake_route, &s2_sharp, 0.8f, 0 };
        call_l2d(&tsk, 0);
        CHECK(g_mock_reassign_calls == 1, "Hook 2: collinear split seg deduped");

        // (d2) Audit Fix #5b: Recycled RouteSegment* pointer with REVERSED direction MUST trigger!
        {
            MockSeg s_rec = s2_sharp; // same pointer &s_rec reused with reversed heading
            MockTask tsk_rec = tsk;
            tsk_rec.cursor = { &fake_route, &s1_gentle, 0.65f, 0 }; // rem = 9.9m <= 12m
            s1_gentle.next = &s_rec; s_rec.prev = &s1_gentle; s_rec.next = nullptr;
            call_l2d(&tsk_rec, 0); // commits onto &s_rec and marks (&tsk_rec, &fake_route, &s_rec, South)
            int before = g_mock_reassign_calls;
            // Flip s_rec in-place to North (same pointer, opposite direction!)
            s_rec.back_x = 0.0f; s_rec.back_z = -1.0f; // fwd = North (0, +1)
            for (int i = 0; i < 8; ++i) mems_buf[i].heading_u16 = 32768; // soldiers facing South
            call_l2d(&tsk_rec, 0);
            CHECK(g_mock_reassign_calls == before + 1, "Audit Fix #5b: recycled seg ptr with reversed dir triggers reassign!");
            s1_gentle.next = &w_hairpin;
            for (int i = 0; i < 8; ++i) mems_buf[i].heading_u16 = 0;
        }

        // (e) Second 180 bend -> triggers again (s3_collinear len=50m, t=0.8 -> rem=10m <= 12m!)
        for (int i = 0; i < 8; ++i) mems_buf[i].heading_u16 = 32768; // South
        tsk.cursor = { &fake_route, &s3_collinear, 0.8f, 0 };
        call_l2d(&tsk, 0);
        CHECK(g_mock_reassign_calls == 4, "Hook 2: double-180 2nd bend triggers");
        CHECK(tsk.cursor.seg == &s4_return2 && std::fabs(tsk.cursor.t - 0.0f) < 1e-4f,
              "Hook 2 v4.1: double-180 2nd bend commits cursor onto s4_return2(0.0f)");

        // (f) Fresh straight force=1 -> 0; fresh 180 force=1 -> triggers!
        for (int i = 0; i < 8; ++i) mems_buf[i].heading_u16 = 0;
        MockTask tsk_f1 = tsk; tsk_f1.cursor = { &fake_route, &s0, 0.2f, 0 };
        call_l2d(&tsk_f1, 1);
        CHECK(g_mock_reassign_calls == 4, "Hook 2: fresh straight force=1 -> 0");

        MockTask tsk_f1_rev = tsk; tsk_f1_rev.cursor = { &fake_route, &s1_gentle, 0.65f, 0 };
        call_l2d(&tsk_f1_rev, 1);
        CHECK(g_mock_reassign_calls == 5, "Hook 2: force=1 with reversed la_seg triggers");

        // (g) Special navmesh & single-entity skipped
        MockTask tsk_sp = tsk; s2_sharp.sp_inline = 1;
        tsk_sp.cursor = { &fake_route, &s1_gentle, 0.6f, 0 };
        call_l2d(&tsk_sp, 0);
        CHECK(g_mock_reassign_calls == 5, "Hook 2: special navmesh skipped");
        s2_sharp.sp_inline = 0;

        grp.count = 1;
        MockTask tsk_se = tsk; tsk_se.cursor = { &fake_route, &s1_gentle, 0.6f, 0 };
        call_l2d(&tsk_se, 0);
        CHECK(g_mock_reassign_calls == 5, "Hook 2: single-entity skipped");

        std::printf("[PASS] Test 4: Hook 2 (Integrated Wedge-Skip + Native Full Reassign) verified!\n");
    }

    // ---- TEST 5: Hook 3 (Front-Rank Active Median Cursor) ----
    {
        MockSeg s0, s1;
        init_seg(s0, 0, 0, 0, 0, 0, 50, nullptr);
        init_seg(s1, 1, 0, 0, 50, 0, 100, &s0);

        MockMember mems_buf[12] = {};
        void* mem_ptrs[12];
        mems_buf[0].cur_seg = &s0; mems_buf[0].cur_t = 0.10f;
        for (int i = 1; i < 12; ++i) { mems_buf[i].cur_seg = &s1; mems_buf[i].cur_t = 0.40f; }
        for (int i = 0; i < 12; ++i) mem_ptrs[i] = &mems_buf[i];

        int fake_route = 1;
        MockGroup grp = {}; grp.count = 12; grp.members = mem_ptrs;
        MockTask tsk = {}; tsk.group = &grp; tsk.route = &fake_route;
        tsk.cursor = { &fake_route, &s0, 0.10f, 0 };

        g_orig_l2p_calls = 0;
        call_l2p(&tsk);
        CHECK(g_orig_l2p_calls == 1 && tsk.cursor.seg == &s1 && std::fabs(tsk.cursor.t - 0.40f) < 1e-4f,
              "Hook 3: median advances despite stuck m[0]");

        tsk.cursor = { &fake_route, &s1, 0.80f, 0 };
        call_l2p(&tsk);
        CHECK(tsk.cursor.seg == &s1 && std::fabs(tsk.cursor.t - 0.80f) < 1e-4f, "Hook 3: monotonic");

        for (int i = 0; i < 7; ++i) { mems_buf[i].detached = 1; mems_buf[i].cur_seg = &s0; mems_buf[i].cur_t = 0.05f; }
        for (int i = 7; i < 12; ++i) { mems_buf[i].detached = 0; mems_buf[i].cur_seg = &s1; mems_buf[i].cur_t = 0.60f; }
        tsk.cursor = { &fake_route, &s0, 0.05f, 0 };
        call_l2p(&tsk);
        CHECK(tsk.cursor.seg == &s1 && std::fabs(tsk.cursor.t - 0.60f) < 1e-4f, "Hook 3: detached +0x24C filtered");

        // (g2) Audit Fix #5a: p25 waits for outer wing while ignoring stuck leader m[0]:
        // m[0] stuck at s0(0.10), m[1..4] outer wing at s1(0.20), m[5..11] inner wing at s1(0.80) -> p25 (idx 3) = s1(0.20)!
        for (int i = 0; i < 12; ++i) mems_buf[i].detached = 0;
        mems_buf[0].cur_seg = &s0; mems_buf[0].cur_t = 0.10f;
        for (int i = 1; i <= 4; ++i) { mems_buf[i].cur_seg = &s1; mems_buf[i].cur_t = 0.20f; }
        for (int i = 5; i < 12; ++i) { mems_buf[i].cur_seg = &s1; mems_buf[i].cur_t = 0.80f; }
        tsk.cursor = { &fake_route, &s0, 0.10f, 0 };
        call_l2p(&tsk);
        CHECK(tsk.cursor.seg == &s1 && std::fabs(tsk.cursor.t - 0.20f) < 1e-4f,
              "Audit Fix #5a: Hook 3 p25 waits for outer wing while ignoring stuck m[0]");

        // (h) Double-Check Fix #1: 180-deg Parallel Narrow Hairpin (6m offset) MUST NOT teleport across corner B!
        //     Quad_1: (0,0)->(0,50) North; Wedge_180: (0,50)->(-6,50); Quad_2: (-6,50)->(-6,0) South.
        //     Unit is at z=15m (35m before corner B!). Left-wing & drifted soldiers project to Quad_2(0.70)!
        //     Even vanilla task_pre2 tries to jump leader onto Quad_2(0.70)!
        {
            MockSeg q1, w180, q2;
            init_seg(q1,   0, 0,  0,  0,  0, 50, nullptr);
            init_seg(w180, 1, 1,  0, 50, -6, 50, &q1);
            init_seg(q2,   2, 0, -6, 50, -6,  0, &w180);

            MockRoute hr = {}; hr.width_a8 = 0.5f;
            MockMember hm[12] = {};
            void* hmp[12];
            for (int i = 0; i < 12; ++i) {
                hm[i].pos_x   = -4.0f; // drifted slightly West toward return leg!
                hm[i].pos_z   = 15.0f; // only 15m along 50m Leg 1 (35m before corner B!)
                hm[i].cur_seg = &q2;   // 0x142F48B28 min-dist^2 prematurely projects onto Quad_2!
                hm[i].cur_t   = 0.70f;
                hmp[i] = &hm[i];
            }
            MockGroup hgrp = {}; hgrp.count = 12; hgrp.members = hmp;
            MockTask htsk = {}; htsk.group = &hgrp; htsk.route = &hr;
            htsk.cursor = { &hr, &q1, 0.10f, 0 };

            // Also simulate vanilla task_pre2 jumping leader onto q2!
            g_l2p_sim_vanilla_leader_jump = true;
            g_l2p_vanilla_jump_seg = &q2;
            g_l2p_vanilla_jump_t   = 0.70f;
            call_l2p(&htsk);
            g_l2p_sim_vanilla_leader_jump = false;

            CHECK(htsk.cursor.seg == &q1 && std::fabs(htsk.cursor.t - 0.30f) < 1e-4f,
                  "Double-Check Fix #1a: blocks premature 180-deg hairpin jump (Hook 3 + vanilla) and clamps to q1(0.30)!");

            // Collinear split Leg 1 (q1a: 0..25m, q1b: 25..50m) -> w180 -> q2:
            // At z=30m (20m before corner B), must advance smoothly from q1a onto q1b(0.20) WITHOUT jumping to q2!
            MockSeg q1a, q1b, w2, q2b;
            init_seg(q1a, 0, 0,  0,  0,  0, 25, nullptr);
            init_seg(q1b, 1, 0,  0, 25,  0, 50, &q1a);
            init_seg(w2,  2, 1,  0, 50, -6, 50, &q1b);
            init_seg(q2b, 3, 0, -6, 50, -6,  0, &w2);
            for (int i = 0; i < 12; ++i) {
                hm[i].pos_x   = -4.0f;
                hm[i].pos_z   = 30.0f; // past q1a, on q1b (t=0.20), still 20m before corner B!
                hm[i].cur_seg = &q2b;
                hm[i].cur_t   = 0.40f;
            }
            htsk.cursor = { &hr, &q1a, 0.90f, 0 };
            call_l2p(&htsk);
            CHECK(htsk.cursor.seg == &q1b && std::fabs(htsk.cursor.t - 0.20f) < 1e-4f,
                  "Double-Check Fix #1b: collinear split advances smoothly q1a->q1b(0.20) while still blocking jump to q2b!");

            // Once unit reaches z=40m (10m remaining <= 12m unified threshold), crossing onto q2 IS ALLOWED!
            for (int i = 0; i < 12; ++i) {
                hm[i].pos_x   = -3.0f;
                hm[i].pos_z   = 40.0f;
                hm[i].cur_seg = &q2;
                hm[i].cur_t   = 0.10f;
            }
            htsk.cursor = { &hr, &q1, 0.80f, 0 }; // rem = 10m <= 12m
            call_l2p(&htsk);
            CHECK(htsk.cursor.seg == &q2 && std::fabs(htsk.cursor.t - 0.10f) < 1e-4f,
                  "Double-Check Fix #1c: once within 12m unified commit dist of corner B, crossing onto q2 is allowed!");
        }

        // (i) Double-Check Fix #2: Conservative Airborne Guard (UnitRoot + 0x154 != 0)
        //     Flying units MUST bypass Hook 2 (slot_reassign), Hook 3 (task_pre2), and Hook 5 (route_eval)!
        {
            MockUnitRoot air_root = {};
            air_root.airborne_state = 1;
            MockRoute air_route = {};
            air_route.unit_root = &air_root;
            air_route.width_a8  = 0.5f;

            MockSeg aq0, aw180, aq180;
            init_seg(aq0,   0, 0, 0,  0, 0, 50, nullptr);
            init_seg(aw180, 1, 1, 0, 50, 1, 50, &aq0);
            init_seg(aq180, 2, 0, 1, 50, 1,  0, &aw180);

            // Hook 5 (route_eval) skips airborne route
            bsc_v4::RouteCursor ac = { &air_route, &aw180, 0.25f, 0 };
            g_last_route_eval_seg = nullptr;
            call_l1(&air_route, &ac);
            CHECK(g_last_route_eval_seg == &aw180 && std::fabs(g_last_route_eval_t - 0.25f) < 1e-4f,
                  "Double-Check Fix #2a: Hook 5 bypasses airborne UnitRoot (+0x154 != 0)");

            // Hook 2 (group_dispatch) skips airborne group
            MockMember am[8] = {};
            void* amp[8];
            for (int i = 0; i < 8; ++i) { am[i].heading_u16 = 0; am[i].cur_seg = &aq180; am[i].cur_t = 0.5f; amp[i] = &am[i]; }
            int fake_form = 1;
            MockGroup agrp = {}; agrp.count = 8; agrp.members = amp; agrp.unit_root = &air_root; agrp.formation = &fake_form;
            MockTask atsk = {}; atsk.group = &agrp; atsk.route = &air_route;
            atsk.cursor = { &air_route, &aq0, 0.70f, 0 };
            int before_re = g_mock_reassign_calls;
            call_l2d(&atsk, 0);
            CHECK(g_mock_reassign_calls == before_re, "Double-Check Fix #2b: Hook 2 bypasses airborne UnitRoot");

            // Hook 3 (task_pre2) skips airborne group
            atsk.cursor = { &air_route, &aq0, 0.10f, 0 };
            call_l2p(&atsk);
            CHECK(atsk.cursor.seg == &aq0 && std::fabs(atsk.cursor.t - 0.10f) < 1e-4f,
                  "Double-Check Fix #2c: Hook 3 bypasses airborne UnitRoot");
        }

        std::printf("[PASS] Test 5: Hook 3 (p25 Cursor + Hairpin-Jump Guard) & Airborne Guard verified!\n");
    }

    // ---- TEST 6: Hook 4 (Stage-1 Anti-Bunching) ----
    {
        using bsc_v4::Stage1Decision;
        CHECK(bsc_v4::evaluate_stage1_gate(0, 0, 1, 0, 1, 0, 0, 0, 0, 10) == Stage1Decision::KeepNormal, "L4 straight");
        CHECK(bsc_v4::evaluate_stage1_gate(0, 0, 1, 0, 0.707f, -0.707f, 0, 0, 5, 5) == Stage1Decision::KeepNormal, "L4 gentle 45");
        CHECK(bsc_v4::evaluate_stage1_gate(0, 0, 1, 0, 0, -1, 0, 0, 5, 5) == Stage1Decision::SkipSharpTurn, "L4 sharp 90");
        CHECK(bsc_v4::evaluate_stage1_gate(0, 0, 1, 0, -1, 0, 0, 0, 0, 5) == Stage1Decision::SkipSharpTurn, "L4 sharp 180");
        CHECK(bsc_v4::evaluate_stage1_gate(0, 0, 1, 0, 1, 0, 0, 10, 0, 5) == Stage1Decision::SkipBackwardSlot, "L4 backward");
        CHECK(bsc_v4::evaluate_stage1_gate(1, 0, 1, 0, -1, 0, 0, 0, 0, 5) == Stage1Decision::KeepSpecialNavmesh, "L4 special");
        std::printf("[PASS] Test 6: Hook 4 (Stage-1 Anti-Bunching) verified!\n");
    }

    // ---- TEST 7: Hook 6 (Shift ATTACK -> EXIT MOVE 7.0s — All 10 Anti-Pitfall Scenarios) ----
    {
        MockUnitRoot cav_root = {}, target_a = {}, target_b = {};
        MockGroup cav_grp = {};
        cav_grp.count = 48u; // cavalry squad -> min_engaged = 3
        cav_grp.unit_root = &cav_root;
        cav_root.group = &cav_grp;

        uintptr_t melee_task_obj  = MOCK_VT_MELEE_SHORTTASK;
        uintptr_t ranged_task_obj = MOCK_VT_RANGED_TASK;
        MockArena arena = {};
        arena.task_count = 1u;
        arena.recs[0] = { &melee_task_obj, 0x60 };

        bsc_v4::GroupContactEntry contacts[2] = {};
        MockQueueCtx q = {};
        q.unit_root = &cav_root;
        q.arena     = &arena;

        // (1) Chase / Approach ticks (engaged_members == 0): 120 ticks (12s) MUST NOT trigger!
        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 101u, &target_a, nullptr, true);
        setup_slot_move(q, 1, 102u, false);
        cav_grp.cf0_count = 0u; cav_grp.cf0_data = nullptr;
        g_mock_l6_pops = 0;
        for (int t = 0; t < 120; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u && g_mock_l6_pops == 0,
              "Hook 6 (1): chase/approach ticks add 0ms and never trigger");

        // (2) Wrong-target contact (engaged with target_b != target_a): 100 ticks MUST NOT trigger!
        contacts[0] = { &target_b, 20u, 50u };
        cav_grp.cf0_count = 1u; cav_grp.cf0_data = contacts;
        for (int t = 0; t < 100; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u && g_mock_l6_pops == 0,
              "Hook 6 (2): wrong-target contact adds 0ms and never triggers");

        // (3a) Grazing straggler on 48-cav (engaged_members = 2 < min_eng=3): 100 ticks MUST NOT trigger!
        contacts[0] = { &target_a, 2u, 50u };
        cav_grp.cf0_count = 1u; cav_grp.cf0_data = contacts;
        for (int t = 0; t < 100; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u && g_mock_l6_pops == 0,
              "Hook 6 (3a): grazing straggler (<3 on 48-cav) adds 0ms");

        // (4) Genuine contact (engaged_members = 5 >= 3): 69 ticks (6900ms) holds; 70th tick (7000ms) triggers
        //     synchronously in exact SC5 teardown order: arena_clear -> group_stop_reset -> group_member_stop -> pop!
        contacts[0] = { &target_a, 5u, 1u };
        for (int t = 0; t < 69; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u && g_mock_l6_pops == 0,
              "Hook 6 (4a): 6900ms < 7000ms still engaged");
        g_teardown_seq = g_arena_clear_seq = g_group_stop_seq = g_member_stop_seq = 0;
        call_l6(&q); // 70th tick = 7000ms!
        CHECK(g_arena_clear_seq == 1 && g_group_stop_seq == 2 && g_member_stop_seq == 3,
              "Hook 6 (4b): 3-step SC5 teardown ran in exact order (arena_clear -> group_stop_reset -> group_member_stop)");
        CHECK(arena.task_count == 0u, "Hook 6 (4c): arena cleared before AttackOrder pop");
        CHECK(q.q_count == 1u && q.q_head == 1u && g_mock_l6_pops == 1,
              "Hook 6 (4d): AttackOrder popped cleanly to queued MoveOrder at slot 1");
        CHECK(q.new_order_flags == 0x0101u,
              "Hook 6 (4e): sets queue_ctx+0x2D1C = 0x0101 AFTER pop so FUN_143021c9c exits 0x3C78 melee FSM!");

        // (3b) Single-entity monster/lord (grp.count = 1 -> min_eng = 1): engaged_members = 1 triggers at 7000ms!
        MockUnitRoot lord_root = {};
        MockGroup lord_grp = {};
        lord_grp.count = 1u; lord_grp.unit_root = &lord_root; lord_root.group = &lord_grp;
        contacts[0] = { &target_a, 1u, 1u };
        lord_grp.cf0_count = 1u; lord_grp.cf0_data = contacts;
        arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
        MockQueueCtx ql = {}; ql.unit_root = &lord_root; ql.arena = &arena;
        ql.q_head = 39u; ql.q_count = 2u; // wrap-around ring test (slot 39 -> slot 0)!
        setup_slot_attack(ql, 39u, 201u, &target_a, nullptr, true);
        setup_slot_move(ql, 0u, 202u, false);
        for (int t = 0; t < 70; ++t) call_l6(&ql);
        CHECK(ql.q_count == 1u && ql.q_head == 0u,
              "Hook 6 (3b): single-entity (min_eng=1) + ring-buffer wrap (39->0) triggers at 7000ms");

        // (5) Single non-queued AttackOrder (q_count == 1): 120 ticks MUST NOT pop!
        arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
        contacts[0] = { &target_a, 10u, 1u };
        cav_grp.cf0_count = 1u; cav_grp.cf0_data = contacts;
        q.q_head = 0; q.q_count = 1;
        setup_slot_attack(q, 0, 301u, &target_a, nullptr, true);
        for (int t = 0; t < 120; ++t) call_l6(&q);
        CHECK(q.q_count == 1u && q.q_head == 0u, "Hook 6 (5): plain AttackOrder (q_count==1) never auto-pops");

        // (6) Attack -> Attack (next slot is AttackOrder, NOT MoveOrder): 100 ticks MUST NOT pop!
        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 302u, &target_a, nullptr, true);
        setup_slot_attack(q, 1, 303u, &target_b, nullptr, false);
        for (int t = 0; t < 100; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u, "Hook 6 (6): Attack -> Attack never auto-pops");

        // (7a) Ranged Attack (top_task = RangedAttackShortTask): MUST NOT pop!
        arena.task_count = 1u; arena.recs[0] = { &ranged_task_obj, 0x60 };
        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 304u, &target_a, nullptr, true);
        setup_slot_move(q, 1, 305u, false);
        for (int t = 0; t < 100; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u, "Hook 6 (7a): RangedAttackShortTask excluded");

        // (7b) Field Attack with non-null order+0x48 targeting descriptor (live WH3 VT 0x03917108) MUST WORK,
        //      while Siege Building/Gate Attack (target_root == nullptr) MUST BE EXCLUDED!
        int fake_target_desc = 1;
        arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 306u, nullptr, &fake_target_desc, true);
        setup_slot_move(q, 1, 307u, false);
        for (int t = 0; t < 100; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u, "Hook 6 (7b-1): Siege gate/wall attack (target_root==null) excluded");

        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 308u, &target_a, &fake_target_desc, true); // non-null +0x48 like real WH3 field attack!
        setup_slot_move(q, 1, 309u, false);
        for (int t = 0; t < 70; ++t) call_l6(&q);
        CHECK(q.q_count == 1u && q.q_head == 1u, "Hook 6 (7b-2): Field attack with non-null +0x48 descriptor triggers at 7000ms!");
        arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };

        // (8) Manual RMB Cancel mid-fight (at 4000ms player issues MoveOrder -> tracker cleared;
        //     later re-queuing Attack -> Move starts fresh at 0ms, NOT 4000ms!)
        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 401u, &target_a, nullptr, true);
        setup_slot_move(q, 1, 402u, false);
        for (int t = 0; t < 40; ++t) call_l6(&q); // 4000ms accumulated
        CHECK(q.q_count == 2u, "Hook 6 (8a): 4000ms still fighting");
        // Player issues manual RMB MoveOrder -> queue cleared to MoveOrder at slot 0!
        q.q_head = 0; q.q_count = 1;
        setup_slot_move(q, 0, 403u, true);
        call_l6(&q); // clears cav_root tracker entry
        // Player later queues a fresh Shift Attack (serial 404) -> Move (serial 405):
        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 404u, &target_a, nullptr, true);
        setup_slot_move(q, 1, 405u, false);
        for (int t = 0; t < 69; ++t) call_l6(&q); // if stale 4000ms remained, would have popped at tick 30!
        CHECK(q.q_count == 2u && q.q_head == 0u, "Hook 6 (8b): manual RMB cancel wiped tracker (no stale 4000ms)");
        call_l6(&q); // 70th tick -> pops!
        CHECK(q.q_count == 1u && q.q_head == 1u, "Hook 6 (8c): fresh Attack after cancel pops at exact 7000ms");

        // (9) Second Charge Anti-Stale-Credit Test (A1 serial=501 -> EXIT P1 -> A2 serial=503 -> EXIT P2):
        //     A2 against the SAME target_a MUST start from 0ms and require a full 7000ms!
        arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
        q.q_head = 0; q.q_count = 4;
        setup_slot_attack(q, 0, 501u, &target_a, nullptr, true);
        setup_slot_move(q,   1, 502u, false);
        setup_slot_attack(q, 2, 503u, &target_a, nullptr, false);
        setup_slot_move(q,   3, 504u, false);
        for (int t = 0; t < 70; ++t) call_l6(&q);
        CHECK(q.q_head == 1u && q.q_count == 3u, "Hook 6 (9a): 1st charge A1 popped to EXIT P1 (preserving A2->P2)");
        // Simulate P1 MoveOrder finishing and advancing to A2 (slot 2, started=1, fresh MeleeAttackShortTask):
        q.q_head = 2u; q.q_count = 2u;
        q.slots[2].raw[bsc_v4::SLOT_OFF_STARTED] = 1;
        arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
        for (int t = 0; t < 69; ++t) call_l6(&q);
        CHECK(q.q_head == 2u && q.q_count == 2u, "Hook 6 (9b): 2nd charge A2 requires full fresh 7000ms (zero stale credit)");
        call_l6(&q);
        CHECK(q.q_head == 3u && q.q_count == 1u, "Hook 6 (9c): 2nd charge A2 pops cleanly to EXIT P2 at 7000ms");

        // (10) Configurable hold_ms + flag bit-5 toggle
        CHECK(bsc_v4_set_attack_exit_ms(499u) == -1, "Hook 6 (10a): hold_ms < 500 rejected");
        CHECK(bsc_v4_set_attack_exit_ms(30001u) == -1, "Hook 6 (10b): hold_ms > 30000 rejected");
        CHECK(bsc_v4_set_attack_exit_ms(3000u) == 0, "Hook 6 (10c): hold_ms=3000 accepted");
        arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
        q.q_head = 0; q.q_count = 2;
        setup_slot_attack(q, 0, 601u, &target_a, nullptr, true);
        setup_slot_move(q, 1, 602u, false);
        // Bit 5 OFF -> disabled even past 3000ms
        bsc_v4_set_flags(0x5Fu);
        for (int t = 0; t < 40; ++t) call_l6(&q);
        CHECK(q.q_count == 2u && q.q_head == 0u, "Hook 6 (10d): bit-5 flag disables Hook 6 cleanly");
        // Bit 5 ON -> triggers at 30 ticks (3000ms)
        bsc_v4_set_flags(0x7Fu);
        for (int t = 0; t < 29; ++t) call_l6(&q);
        CHECK(q.q_count == 2u, "Hook 6 (10e): 2900ms < 3000ms custom hold");
        call_l6(&q);
        CHECK(q.q_count == 1u && q.q_head == 1u, "Hook 6 (10f): 3000ms custom hold triggered cleanly");
        CHECK(bsc_v4_set_attack_exit_ms(7000u) == 0, "Hook 6 (10g): restored 7000ms default");

        // (11) Seamless Shift MOVE -> ATTACK handoff (eliminates 2-4s stop-and-reform stall before AttackOrder!)
        {
            MockMember mv_mems[4] = {};
            void* mv_ptrs[4];
            for (int i = 0; i < 4; ++i) {
                mv_mems[i].pos_x = 0.0f; mv_mems[i].pos_y = 0.0f; mv_mems[i].pos_z = 0.0f;
                mv_ptrs[i] = &mv_mems[i];
            }
            cav_grp.count = 4u;
            cav_grp.members = mv_ptrs;

            // (11a) 40m flanking move -> AttackOrder: mock_get_speed=7.0 -> commit_r=9.45m (<= 0.4*40=16m)
            //       At z=0 (40m left) & z=28 (12m left) -> stays on MoveOrder; at z=32 (8m left <= 9.45m) -> hands off!
            arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
            q.q_head = 0; q.q_count = 2;
            setup_slot_move(q, 0, 701u, true, 0.0f, 0.0f, 40.0f, 1u); // ticks=1
            setup_slot_attack(q, 1, 702u, &target_a, nullptr, false);
            call_l6(&q); // init_dist = 40.0m, ticks=1 < 3
            CHECK(q.q_head == 0u && q.q_count == 2u, "Hook 6 (11a-1): 40m out stays on MoveOrder");

            for (int i = 0; i < 4; ++i) mv_mems[i].pos_z = 28.0f; // 12m remaining > 9.45m
            *reinterpret_cast<uint32_t*>(q.slots[0].raw + bsc_v4::SLOT_OFF_ACTIVE_TICKS) = 15u;
            call_l6(&q);
            CHECK(q.q_head == 0u && q.q_count == 2u, "Hook 6 (11a-2): 12m > 9.45m commit_r still moving to flank");

            // Vertical height guard (siege wall: dest_y=10m vs unit y=0m -> dy=10m >= 5m -> MUST NOT hand off!)
            for (int i = 0; i < 4; ++i) mv_mems[i].pos_z = 35.0f; // 5m XZ, but on different elevation!
            *reinterpret_cast<float*>(q.slots[0].raw + bsc_v4::SLOT_OFF_ORDER + bsc_v4::ORDER_OFF_MOVE_POS_REC + 4) = 10.0f;
            call_l6(&q);
            CHECK(q.q_head == 0u && q.q_count == 2u, "Hook 6 (11a-3): vertical elevation guard (dy>=5m) blocks premature handoff");

            // Same elevation (y=0) at 8m remaining <= 9.45m -> seamless handoff to AttackOrder!
            *reinterpret_cast<float*>(q.slots[0].raw + bsc_v4::SLOT_OFF_ORDER + bsc_v4::ORDER_OFF_MOVE_POS_REC + 4) = 0.0f;
            for (int i = 0; i < 4; ++i) mv_mems[i].pos_z = 32.0f;
            call_l6(&q);
            CHECK(q.q_head == 1u && q.q_count == 1u && arena.task_count == 0u,
                  "Hook 6 (11a-4): <=9.45m seamlessly hands off MoveOrder -> AttackOrder without stopping!");

            // (11b) Short 12m move -> proportional cap (0.40 * 12 = 4.8m): at 8m left MUST NOT skip; at 4m left hands off!
            for (int i = 0; i < 4; ++i) mv_mems[i].pos_z = 0.0f;
            arena.task_count = 1u; arena.recs[0] = { &melee_task_obj, 0x60 };
            q.q_head = 0; q.q_count = 2;
            setup_slot_move(q, 0, 703u, true, 0.0f, 0.0f, 12.0f, 5u);
            setup_slot_attack(q, 1, 704u, &target_a, nullptr, false);
            call_l6(&q); // init_dist = 12m
            for (int i = 0; i < 4; ++i) mv_mems[i].pos_z = 4.0f; // 8m left (> 4.8m cap)
            call_l6(&q);
            CHECK(q.q_head == 0u && q.q_count == 2u, "Hook 6 (11b-1): short 12m move respects 40% proportional cap (8m > 4.8m)");
            for (int i = 0; i < 4; ++i) mv_mems[i].pos_z = 8.0f; // 4m left (<= 4.8m cap)
            call_l6(&q);
            CHECK(q.q_head == 1u && q.q_count == 1u, "Hook 6 (11b-2): short 12m move hands off cleanly at 4m remaining");

            // (11c) Move -> Move and single MoveOrder MUST NEVER be touched by Move->Attack handoff!
            for (int i = 0; i < 4; ++i) mv_mems[i].pos_z = 35.0f;
            q.q_head = 0; q.q_count = 2;
            setup_slot_move(q, 0, 705u, true, 0.0f, 0.0f, 40.0f, 20u);
            setup_slot_move(q, 1, 706u, false, 0.0f, 0.0f, 80.0f, 0u);
            call_l6(&q);
            CHECK(q.q_head == 0u && q.q_count == 2u, "Hook 6 (11c): Move -> Move untouched");

            // (11d) Bit 6 flag toggle disables Move -> Attack handoff cleanly
            bsc_v4_set_flags(0x3Fu);
            q.q_head = 0; q.q_count = 2;
            setup_slot_move(q, 0, 707u, true, 0.0f, 0.0f, 40.0f, 20u);
            setup_slot_attack(q, 1, 708u, &target_a, nullptr, false);
            call_l6(&q);
            CHECK(q.q_head == 0u && q.q_count == 2u, "Hook 6 (11d): bit-6 flag disables Move->Attack handoff");
            bsc_v4_set_flags(0x7Fu);
        }

        std::printf("[PASS] Test 7: Hook 6 (Shift ATTACK -> EXIT MOVE 7.0s + Seamless MOVE -> ATTACK — all 11 scenarios) verified!\n");
    }

    // ---- TEST 8: Hot Disable/Enable, Telemetry Snapshot & Byte-Exact Uninstall ----
    {
        CHECK(bsc_v4_disable() == 0, "hot disable");
        CHECK(bsc_v4_enable()  == 0, "hot enable");
        CHECK(bsc_v4_set_flags(0x7Fu) == 0, "set all 7 flags");

        BscV4StatsSnapshot st = {};
        bsc_v4_get_stats(&st);
        CHECK(st.l1_route_eval_calls >= 10 && st.l1_wedge_skips == 8 &&
              st.l1_wedge_kept_gentle == 1 && st.l1_wedge_kept_special == 3, "stats Hook 5 (L1 wedge-skip + Hook 2 commits) exact");
        CHECK(st.l3_fold_cuts >= 5 && st.l3_extrap_ranks >= 7 && st.l3_wall_rollbacks == 1, "stats Hook 1 (L3) exact");
        CHECK(st.l2_reassign_triggers == 5 && st.l2_reassign_skip_special == 1, "stats Hook 2 (L2 reassign) exact");
        CHECK(st.l2_cursor_advances == 6, "stats Hook 3 (L2 cursor) exact");
        CHECK(st.l2_hairpin_jumps_blocked >= 25, "stats Hook 3 hairpin jumps blocked");
        CHECK(st.airborne_skips == 3, "stats airborne skips exact (Hooks 5, 2, 3)");
        CHECK(st.l6_queue_ticks >= 900 && st.l6_attack_tracked >= 9 &&
              st.l6_attack_engaged_ticks >= 670 && st.l6_attack_exits_triggered == 7 &&
              st.l6_move_to_attack_handoffs == 2,
              "stats Hook 6 (L6 attack->exit + move->attack telemetry) exact");

        CHECK(bsc_v4_uninstall() == 0, "uninstall rc == 0");
        CHECK(std::memcmp(s_l3,  snap_l3,  15) == 0, "Hook 1 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l2d, snap_l2d, 18) == 0, "Hook 2 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l2p, snap_l2p, 17) == 0, "Hook 3 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l4,  snap_l4,  16) == 0, "Hook 4 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l1,  snap_l1,  16) == 0, "Hook 5 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l6,  snap_l6,  15) == 0, "Hook 6 bytes restored byte-for-byte");
        std::printf("[PASS] Test 8: Hot toggle, 26-field telemetry & byte-exact 6-hook uninstall verified!\n");
    }

    // ---- TEST 9: Multi-Threaded Hot Install / Disable / Enable / Uninstall Stress Test ----
    {
        MockRoute rt = {}; rt.width_a8 = 0.5f;
        MockSeg q0, w180, q180;
        init_seg(q0,   0, 0, 0,  0, 0, 50, nullptr);
        init_seg(w180, 1, 1, 0, 50, 1, 50, &q0);
        init_seg(q180, 2, 0, 1, 50, 1,  0, &w180);

        std::atomic<bool> stop_workers{false};
        std::atomic<uint64_t> worker_calls{0};
        std::vector<std::thread> workers;
        for (int t = 0; t < 4; ++t) {
            workers.emplace_back([&, t]() {
                float pt[2] = { 0.0f, 10.0f };
                while (!stop_workers.load(std::memory_order_acquire)) {
                    bsc_v4::RouteCursor c = { &rt, (t & 1) ? &w180 : &q0, 0.3f, 0 };
                    call_l1(&rt, &c);
                    call_l3(nullptr, 1, nullptr);
                    call_l6(nullptr);
                    reinterpret_cast<bsc_v4::SegLookupFn>(s_l4)(0, pt, &q0);
                    worker_calls.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }

        for (int cycle = 0; cycle < 10; ++cycle) {
            int irc = bsc_v4::install_hooks_custom(
                0,
                s_l3,  snap_l3,  15,
                s_l2d, snap_l2d, 18,
                s_l2p, snap_l2p, 17,
                s_l4,  snap_l4,  16,
                s_l1,  snap_l1,  16,
                s_l6,  snap_l6,  15,
                apis
            );
            CHECK(irc == 0, "MT stress: install rc == 0");
            Sleep(5);
            CHECK(bsc_v4_disable() == 0, "MT stress: disable rc == 0");
            Sleep(2);
            CHECK(bsc_v4_enable() == 0, "MT stress: enable rc == 0");
            Sleep(5);
            CHECK(bsc_v4_uninstall() == 0, "MT stress: uninstall rc == 0");
            CHECK(std::memcmp(s_l1, snap_l1, 16) == 0, "MT stress: Hook 5 restored cleanly");
            CHECK(std::memcmp(s_l3, snap_l3, 15) == 0, "MT stress: Hook 1 restored cleanly");
            CHECK(std::memcmp(s_l6, snap_l6, 15) == 0, "MT stress: Hook 6 restored cleanly");
        }

        stop_workers.store(true, std::memory_order_release);
        for (auto& w : workers) w.join();
        CHECK(worker_calls.load() > 1000, "MT stress: workers executed >1000 concurrent calls");
        std::printf("[PASS] Test 9: Multi-threaded stress test (10 install/uninstall cycles, %llu concurrent calls) passed!\n",
                    static_cast<unsigned long long>(worker_calls.load()));
    }

    VirtualFree(s_l3,  0, MEM_RELEASE);
    VirtualFree(s_l2d, 0, MEM_RELEASE);
    VirtualFree(s_l2p, 0, MEM_RELEASE);
    VirtualFree(s_l4,  0, MEM_RELEASE);
    VirtualFree(s_l1,  0, MEM_RELEASE);
    VirtualFree(s_l6,  0, MEM_RELEASE);
}

int main() {
    test_exe_bytes();
    test_all_hooks();
    std::printf("\nALL %d OFFLINE CHECKS PASSED!\n", g_tests_passed);
    return 0;
}
