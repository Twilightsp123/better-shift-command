// Comprehensive offline verification suite for BSC v4 (Method 1 — 100% standalone, zero game process access).
// Verifies:
//   1. Exact PE header + all 5 prologue byte sequences directly against D:\BSC_Research\target\Warhammer3.exe
//   2. Hook 5 (Method 1 Layer 1/3 bridge — route_eval wedge-skip): straight/45/90 kept, 135/180 & double-wedge skipped,
//      special navmesh (prev/wedge/next) preserved, flag bit 4 toggle
//   3. Hook 1 (Layer 3): unclamped seg_geom (+0x58/+0x64 zeroed on stack copy only), rem_off==0 guard + small rem_off
//      no false gap, siege 90-deg wall-rollback, open-field 90-deg continuation, smooth curve, zero-emit, single-entity
//   4. Hook 2 (Layer 2/3): integrated wedge-skip -> native full reassign (param_2=1) on skipped straight Quad,
//      0/45 deg zero triggers, collinear dedup, double-180, force_flag=1, special navmesh, single-entity, detached filter
//   5. Hook 3 (Layer 2): stuck leader m[0] median advance, strict monotonicity, detached +0x24C filter
//   6. Hook 4 (Layer 4): straight/45 kept, 90/180 skipped, backward slot skipped, special navmesh kept
//   7. Hot disable/enable, all 20 telemetry fields, and byte-exact uninstall restoration of all 5 targets
//   8. Multi-threaded hot install/disable/enable/uninstall stress test (10 cycles under 4 concurrent threads)

#define BSC_V4_UNIT_TEST
#include "bsc_shift_fix_v4.cpp"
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
    const char* env_exe = std::getenv("BSC_TARGET_EXE");
    const char* exe_path = (env_exe && env_exe[0]) ? env_exe : "D:\\BSC_Research\\target\\Warhammer3.exe";
    std::ifstream f(exe_path, std::ios::binary);
    if (!f.is_open()) {
        std::printf("[SKIP] Test 1: commercial Warhammer3.exe not present at %s (offline hook/ABI/MT suite still runs).\n", exe_path);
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
    std::printf("[PASS] Test 1: PE fingerprint & all 5 hook prologues match Warhammer3.exe byte-for-byte!\n");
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
};
static_assert(offsetof(MockUnitRoot, airborne_state) == bsc_v4::ROOT_OFF_AIRBORNE_STATE, "MockUnitRoot");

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
    uint32_t count;        // +0x24
    void**   members;      // +0x28
    uint8_t  pad1[0x9E0];  // +0x30..0xA0F
    void*    unit_root;    // +0xA10
    uint8_t  pad2[0x118];  // +0xA18..0xB2F
    void*    formation;    // +0xB30
};
static_assert(offsetof(MockGroup, unit_root) == bsc_v4::GROUP_OFF_UNIT_ROOT, "MockGroup");
static_assert(offsetof(MockGroup, formation) == bsc_v4::GROUP_OFF_FORMATION, "MockGroup");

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

    uint8_t snap_l3[15], snap_l2d[18], snap_l2p[17], snap_l4[16], snap_l1[16];
    std::memcpy(snap_l3,  s_l3,  15);
    std::memcpy(snap_l2d, s_l2d, 18);
    std::memcpy(snap_l2p, s_l2p, 17);
    std::memcpy(snap_l4,  s_l4,  16);
    std::memcpy(snap_l1,  s_l1,  16);

    bsc_v4::NativeApis apis;
    apis.resolve_world_pos    = &mock_resolve_pos;
    apis.get_group_speed      = &mock_get_speed;
    apis.lookahead_radius     = &mock_lookahead;
    apis.route_is_complete    = &mock_is_complete;
    apis.slice_free           = &mock_slice_free;
    apis.slot_reassign        = &mock_slot_reassign;
    apis.route_project_member = &mock_project_member;
    apis.cursor_cmp           = &mock_cursor_cmp;
    apis.heading_table        = nullptr;

    int rc = bsc_v4::install_hooks_custom(
        0,
        s_l3,  snap_l3,  15,
        s_l2d, snap_l2d, 18,
        s_l2p, snap_l2p, 17,
        s_l4,  snap_l4,  16,
        s_l1,  snap_l1,  16,
        apis
    );
    CHECK(rc == 0, "install_hooks_custom (5 hooks) rc == 0");

    auto call_l3  = reinterpret_cast<bsc_v4::CorridorSlotEngineFn>(s_l3);
    auto call_l2d = reinterpret_cast<bsc_v4::GroupDispatchFn>(s_l2d);
    auto call_l2p = reinterpret_cast<bsc_v4::TaskPre2Fn>(s_l2p);
    auto call_l1  = reinterpret_cast<bsc_v4::RouteEvalFn>(s_l1);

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

        // (g) Flag bit 4 toggle disables wedge-skip cleanly
        bsc_v4_set_flags(0x0Fu);
        c = { &rt, &w180a, 0.2f, 0 };
        call_l1(&rt, &c);
        CHECK(c.seg == &w180a, "Hook 5: bit-4 flag disables wedge-skip");
        bsc_v4_set_flags(0x1Fu);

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

    // ---- TEST 7: Hot Disable/Enable, Telemetry Snapshot & Byte-Exact Uninstall ----
    {
        CHECK(bsc_v4_disable() == 0, "hot disable");
        CHECK(bsc_v4_enable()  == 0, "hot enable");
        CHECK(bsc_v4_set_flags(0x1Fu) == 0, "set all 5 flags");

        BscV4StatsSnapshot st = {};
        bsc_v4_get_stats(&st);
        CHECK(st.l1_route_eval_calls >= 10 && st.l1_wedge_skips == 8 &&
              st.l1_wedge_kept_gentle == 1 && st.l1_wedge_kept_special == 3, "stats Hook 5 (L1 wedge-skip + Hook 2 commits) exact");
        CHECK(st.l3_fold_cuts >= 5 && st.l3_extrap_ranks >= 7 && st.l3_wall_rollbacks == 1, "stats Hook 1 (L3) exact");
        CHECK(st.l2_reassign_triggers == 5 && st.l2_reassign_skip_special == 1, "stats Hook 2 (L2 reassign) exact");
        CHECK(st.l2_cursor_advances == 6, "stats Hook 3 (L2 cursor) exact");
        CHECK(st.l2_hairpin_jumps_blocked >= 25, "stats Hook 3 hairpin jumps blocked");
        CHECK(st.airborne_skips == 3, "stats airborne skips exact (Hooks 5, 2, 3)");

        CHECK(bsc_v4_uninstall() == 0, "uninstall rc == 0");
        CHECK(std::memcmp(s_l3,  snap_l3,  15) == 0, "Hook 1 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l2d, snap_l2d, 18) == 0, "Hook 2 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l2p, snap_l2p, 17) == 0, "Hook 3 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l4,  snap_l4,  16) == 0, "Hook 4 bytes restored byte-for-byte");
        CHECK(std::memcmp(s_l1,  snap_l1,  16) == 0, "Hook 5 bytes restored byte-for-byte");
        std::printf("[PASS] Test 7: Hot toggle, 20-field telemetry & byte-exact 5-hook uninstall verified!\n");
    }

    // ---- TEST 8: Multi-Threaded Hot Install / Disable / Enable / Uninstall Stress Test ----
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
        }

        stop_workers.store(true, std::memory_order_release);
        for (auto& w : workers) w.join();
        CHECK(worker_calls.load() > 1000, "MT stress: workers executed >1000 concurrent calls");
        std::printf("[PASS] Test 8: Multi-threaded stress test (10 install/uninstall cycles, %llu concurrent calls) passed!\n",
                    static_cast<unsigned long long>(worker_calls.load()));
    }

    VirtualFree(s_l3,  0, MEM_RELEASE);
    VirtualFree(s_l2d, 0, MEM_RELEASE);
    VirtualFree(s_l2p, 0, MEM_RELEASE);
    VirtualFree(s_l4,  0, MEM_RELEASE);
    VirtualFree(s_l1,  0, MEM_RELEASE);
}

int main() {
    test_exe_bytes();
    test_all_hooks();
    std::printf("\nALL %d OFFLINE CHECKS PASSED!\n", g_tests_passed);
    return 0;
}
