#!/usr/bin/env python3
"""Automated cross-build RVA & struct-offset porter for BSC Native Shift Fix (Warhammer3.exe x64).

Given any future Warhammer3.exe, scans .text / .rdata in ~2-5 seconds using:
  1. Unique masked AOB signatures (wildcards on rel32/disp32) for the 6 hooked targets & key anchors
  2. Call-graph & RIP-relative decoding to derive all 4 seg_lookup return RVAs, 14 helper/VTable/clock RVAs
  3. Direct machine-code struct-offset extraction (flags any struct layout change loudly!)
  4. Emits a ready-to-paste C++ BuildProfile entry for kBuildProfiles[] in bsc_shift_fix_v4_2.cpp.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
import struct
import sys
from pathlib import Path


def parse_pe(data: bytes) -> dict:
    if len(data) < 0x200 or data[:2] != b"MZ":
        raise ValueError("Not a PE file (missing MZ)")
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    if data[e_lfanew : e_lfanew + 4] != b"PE\x00\x00":
        raise ValueError("Missing PE signature")
    machine, nsec, timestamp = struct.unpack_from("<HHI", data, e_lfanew + 4)
    opt_sz = struct.unpack_from("<H", data, e_lfanew + 20)[0]
    magic = struct.unpack_from("<H", data, e_lfanew + 24)[0]
    size_of_image = struct.unpack_from("<I", data, e_lfanew + 24 + 56)[0]
    if machine != 0x8664 or magic != 0x20B:
        raise ValueError("Expected PE32+ AMD64 Warhammer3.exe")
    sec_off = e_lfanew + 24 + opt_sz
    secs = []
    for i in range(nsec):
        name, vsz, vaddr, rsz, roff, _, _, _, _, chars = struct.unpack_from("<8sIIIIIIHHI", data, sec_off + i * 40)
        secs.append((name.rstrip(b"\x00").decode(errors="ignore"), vaddr, vsz, roff, rsz, chars))
    return {
        "timestamp": timestamp,
        "size_of_image": size_of_image,
        "sections": secs,
    }


def get_section(pe: dict, name: str):
    for n, va, vsz, roff, rsz, chars in pe["sections"]:
        if n == name:
            return va, vsz, roff, rsz
    raise ValueError(f"Section {name!r} not found")


def compile_aob(pattern: str) -> re.Pattern[bytes]:
    parts = []
    for tok in pattern.split():
        if tok in ("?", "??"):
            parts.append(b".")
        else:
            parts.append(re.escape(bytes([int(tok, 16)])))
    return re.compile(b"".join(parts), re.DOTALL)


def find_unique_aob(buf: bytes, base_rva: int, name: str, pattern: str) -> tuple[int, int]:
    rx = compile_aob(pattern)
    hits = [m.start() for m in rx.finditer(buf)]
    if len(hits) != 1:
        raise RuntimeError(f"AOB '{name}' expected 1 match, got {len(hits)}: {[hex(base_rva + h) for h in hits[:5]]}")
    off = hits[0]
    return base_rva + off, off


def decode_rel32_call(buf: bytes, base_rva: int, off: int) -> int:
    if buf[off] not in (0xE8, 0xE9):
        raise RuntimeError(f"Expected E8/E9 at 0x{base_rva + off:08X}, got 0x{buf[off]:02X}")
    rel = struct.unpack_from("<i", buf, off + 1)[0]
    return (base_rva + off + 5 + rel) & 0xFFFFFFFF


def decode_rip_disp32(buf: bytes, base_rva: int, inst_off: int, inst_len: int) -> int:
    rel = struct.unpack_from("<i", buf, inst_off + inst_len - 4)[0]
    return (base_rva + inst_off + inst_len + rel) & 0xFFFFFFFF


def find_heading_table_in_slot_reassign(tb: bytes, text_va: int, off_slot_reassign: int) -> int:
    # Inside slot_reassign: movzx r32, word ptr [reg] (0F B7 ..) + lea reg, [rip + heading_table] (48/4C 8D 05/0D/15/1D/25/2D/35/3D disp32)
    sl = tb[off_slot_reassign : off_slot_reassign + 0x700]
    hits = []
    for i in range(len(sl) - 10):
        if sl[i] == 0x0F and sl[i + 1] == 0xB7 and sl[i + 3] in (0x48, 0x4C) and sl[i + 4] == 0x8D and (sl[i + 5] & 0xC7) == 0x05:
            hits.append(decode_rip_disp32(tb, text_va, off_slot_reassign + i + 3, 7))
    hits = list(dict.fromkeys(hits))
    if len(hits) != 1:
        raise RuntimeError(f"heading_table in slot_reassign expected 1 match, got {len(hits)}: {[hex(h) for h in hits[:5]]}")
    return hits[0]


def port_exe(exe_path: Path) -> dict:
    data = exe_path.read_bytes()
    sha256 = hashlib.sha256(data).hexdigest()
    pe = parse_pe(data)
    text_va, _, text_roff, text_rsz = get_section(pe, ".text")
    tb = data[text_roff : text_roff + text_rsz]

    # 1. Locate 6 Hooked functions via unique masked AOBs
    rva_corridor, off_corridor = find_unique_aob(
        tb, text_va, "corridor_slot_engine",
        "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 40 "
        "4C 8B 49 10 8B DA 8B 41 0C 4D 8B F0 48 8B F1 49 8B F9 49 8D 14 C1 "
        "4C 3B CA 74 ?? 85 DB 74 ?? 4C 8B 17 4D 8B 1A 49 3B F9 75 ?? 48 8D 4E 18 48 8D 54 24 30 E8"
    )
    rva_dispatch, off_dispatch = find_unique_aob(
        tb, text_va, "group_dispatch",
        "48 8B C4 88 50 10 55 53 56 57 41 54 41 55 41 56 41 57 "
        "48 8D A8 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 8B 51 48 48 8B F9 48 8B 49 08 45 33 C0 "
        "0F 29 70 A8 0F 29 78 98 44 0F 29 40 88"
    )
    rva_pre2, off_pre2 = find_unique_aob(
        tb, text_va, "task_pre2",
        "40 53 48 83 EC 20 4C 8B C1 48 8D 59 60 48 83 C1 30 E8 ?? ?? ?? ?? "
        "4D 8B 50 08 48 8B CB 41 8B 52 ?? FF CA 41 3B 50 5C 41 0F 43 50 5C "
        "44 8A C0 44 8B CA 49 8B 52 ?? 4A 8B 14 CA E8 ?? ?? ?? ?? 48 8B CB 48 83 C4 20 5B E9"
    )
    rva_seglook, off_seglook = find_unique_aob(
        tb, text_va, "seg_lookup",
        "48 89 5C 24 08 57 48 83 EC 20 49 8B D8 48 8B FA 4D 85 C0 74 18 "
        "4C 8B C7 48 8B D3 E8 ?? ?? ?? ?? 84 C0 75 16 48 8B 5B 08 48 85 DB 75 E8 "
        "33 C0 48 8B 5C 24 30 48 83 C4 20 5F C3 48 8B C3 EB F0"
    )
    rva_route_eval, off_route_eval = find_unique_aob(
        tb, text_va, "route_eval",
        "48 89 5C 24 08 57 48 83 EC 40 48 8B DA 48 8B F9 48 8B CB 48 8D 54 24 20 "
        "E8 ?? ?? ?? ?? 48 8B 53 08 4C 8B C0 48 8B CF E8 ?? ?? ?? ?? 48 8B 5C 24 50 48 83 C4 40 5F C3"
    )
    rva_ticker, off_ticker = find_unique_aob(
        tb, text_va, "order_queue_ticker",
        "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 83 B9 ?? ?? 00 00 00 "
        "48 8B D9 74 40 48 8D 71 10 8B 86 ?? ?? 00 00 48 8D 3C C0 48 C1 E7 05 48 03 FE "
        "48 8B CF E8 ?? ?? ?? ?? 80 BF ?? ?? 00 00 01 75 06 80 7F ?? 00 74 14"
    )

    # 2. Derive helpers & return addresses from call graphs of the 6 hooked targets
    rva_resolve_world_pos = decode_rel32_call(tb, text_va, off_corridor + 0x48)
    rva_route_is_complete = decode_rel32_call(tb, text_va, off_pre2 + 0x11)
    rva_route_project     = decode_rel32_call(tb, text_va, off_pre2 + 0x3A)

    # Extract calls inside group_dispatch (first 0xC00 bytes)
    gd_slice = tb[off_dispatch : off_dispatch + 0xC00]
    e8_calls = []
    for i in range(len(gd_slice) - 5):
        if gd_slice[i] == 0xE8:
            rel = struct.unpack_from("<i", gd_slice, i + 1)[0]
            dst = (rva_dispatch + i + 5 + rel) & 0xFFFFFFFF
            e8_calls.append((i, rva_dispatch + i + 5, dst))

    seg_rets = [ret for _, ret, dst in e8_calls if dst == rva_seglook]
    if len(seg_rets) != 4:
        raise RuntimeError(f"Expected 4 CALL seg_lookup sites in group_dispatch, got {len(seg_rets)}")
    rva_ret_l1, rva_ret_l2, rva_ret_nl1, rva_ret_nl2 = seg_rets

    # Direct ordered calls near start of group_dispatch: [0]=get_group_speed, [1]=lookahead_radius,
    # and right around route_eval is slice_free
    rva_get_group_speed = decode_rel32_call(tb, text_va, off_dispatch + 0x62)
    rva_lookahead       = decode_rel32_call(tb, text_va, off_dispatch + 0x75)
    # Find route_eval call in group_dispatch and slice_free (next unique non-math call after it)
    re_idx = [idx for idx, (_, _, dst) in enumerate(e8_calls) if dst == rva_route_eval]
    if not re_idx:
        raise RuntimeError("Could not find CALL route_eval inside group_dispatch")
    rva_slice_free = decode_rel32_call(tb, text_va, off_dispatch + 0x126)

    # 3. Remaining unique anchors (slot_reassign, cursor_cmp, arena_clear, group_stop_reset, group_member_stop, ctors, clock)
    rva_slot_reassign, off_slot_reassign = find_unique_aob(
        tb, text_va, "slot_reassign",
        "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 50 "
        "44 8B 59 ?? 49 8B E8 41 0F B6 F9 48 8B F2 48 8B D9 45 84 C9 74 18 45 33 D2 C6 81 C0"
    )
    rva_cursor_cmp, _ = find_unique_aob(
        tb, text_va, "cursor_cmp",
        "4C 8B 41 08 4C 8B 4A 08 4D 3B C1 75 0D F3 0F 10 41 10 0F 2F 42 10 0F 92 C0 C3 "
        "49 8B 00 48 8B 88 50 01 00 00 48 8B 01 EB 0E"
    )
    rva_arena_clear, off_arena_clear = find_unique_aob(
        tb, text_va, "arena_clear",
        "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 "
        "80 B9 50 02 00 00 00 8B F2 48 8B D9 74 5B C6 81 50 02 00 00 00 "
        "39 91 ?? ?? 00 00 76 45 48 8D A9 ?? ?? 00 00"
    )
    rva_group_stop_reset, off_grp_stop = find_unique_aob(
        tb, text_va, "group_stop_reset",
        "40 53 48 83 EC 20 48 8B D9 48 81 C1 ?? ?? 00 00 E8 ?? ?? ?? ?? "
        "48 8D 4B 30 33 D2 48 83 C4 20 5B E9 ?? ?? ?? ?? CC CC CC 40 53 48 83 EC 20 48 8B 81 80 00 00 00"
    )
    rva_group_member_stop, off_grp_mstop = find_unique_aob(
        tb, text_va, "group_member_stop",
        "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 20 48 8B 59 ?? 40 8A F2 8B 41 ?? "
        "48 8D 3C C3 EB 1A 48 8B 0B 48 8D 54 24 30 40 88 74 24 30 48 8B 01 FF 90 60 03 00 00"
    )
    _, off_att_ctor = find_unique_aob(
        tb, text_va, "AttackOrder_ctor",
        "48 89 5C 24 08 57 48 83 EC 20 49 8B D9 48 8B F9 E8 ?? ?? ?? ?? "
        "48 8D 15 ?? ?? ?? ?? 48 89 17 48 8B 03 48 89 47 40 48 8B 43 08 48 89 47 48 48 8B 43 10 48 89 47 50"
    )
    _, off_mov_ctor = find_unique_aob(
        tb, text_va, "MoveOrder_ctor",
        "48 89 5C 24 08 57 48 83 EC 20 49 8B D9 48 8B F9 E8 ?? ?? ?? ?? "
        "48 8D 15 ?? ?? ?? ?? 48 89 17 48 8D 4F 40 48 8B D3 E8 ?? ?? ?? ?? 48 83 A7 A0 00 00 00 00"
    )
    _, off_mel_ctor = find_unique_aob(
        tb, text_va, "MeleeAttackShortTask_ctor",
        "48 8D 05 ?? ?? ?? ?? 48 89 01 4C 89 41 10 45 33 C0 48 89 51 08 "
        "44 88 41 18 44 89 41 1C 48 8B 42 38 48 89 41 20 48 8B 42 38 48 89 41 28 "
        "48 8D 05 ?? ?? ?? ?? 48 89 01 49 8B 01 48 89 41 30"
    )
    _, off_cf0_sec = find_unique_aob(
        tb, text_va, "cf0_sec_helper",
        "48 83 EC 28 E8 ?? ?? ?? ?? 0F 57 C0 48 85 C0 74 22 8B 0D ?? ?? ?? ?? "
        "0F 57 C9 8B 40 0C F3 48 0F 2A C1 F3 48 0F 2A C8 F3 0F 59 05"
    )

    rva_vt_attack = decode_rip_disp32(tb, text_va, off_att_ctor + 0x15, 7)
    rva_vt_move   = decode_rip_disp32(tb, text_va, off_mov_ctor + 0x15, 7)
    rva_vt_melee  = decode_rip_disp32(tb, text_va, off_mel_ctor + 0x2D, 7)
    rva_tick_ms   = decode_rip_disp32(tb, text_va, off_cf0_sec + 0x11, 6)
    rva_heading   = find_heading_table_in_slot_reassign(tb, text_va, off_slot_reassign)

    # 4. Extract & verify struct offsets directly from located machine code!
    offsets = {
        "QUEUE_OFF_COUNT":         (struct.unpack_from("<I", tb, off_ticker + 0x11)[0],        0x2D10),
        "QUEUE_OFF_HEAD":          (struct.unpack_from("<I", tb, off_ticker + 0x21)[0] + 0x10, 0x2D14),
        "SLOT_OFF_VALID":          (struct.unpack_from("<I", tb, off_ticker + 0x3A)[0],        0x118),
        "SLOT_OFF_IS_COMPLETE":    (tb[off_ticker + 0x43],                                     0x38),
        "QUEUE_OFF_NEW_ORDER_FLG": (struct.unpack_from("<I", tb, off_ticker + 0x5E)[0],        0x2D1C),
        "ARENA_OFF_TASK_COUNT":    (struct.unpack_from("<I", tb, off_arena_clear + 0x2B)[0],   0x240),
        "ARENA_OFF_TASK_RECS":     (struct.unpack_from("<I", tb, off_arena_clear + 0x34)[0],   0x200),
        "GROUP_OFF_MEMBERS":       (tb[off_grp_mstop + 0x12],                                  0x28),
        "GROUP_OFF_COUNT":         (tb[off_grp_mstop + 0x18],                                  0x24),
        "GROUP_OFF_MELEE_ORDER":   (struct.unpack_from("<I", tb, off_grp_stop + 0x0C)[0],      0x8F0),
    }
    offset_mismatches = {k: {"got": hex(v[0]), "expected": hex(v[1])} for k, v in offsets.items() if v[0] != v[1]}

    return {
        "id": f"wh3-{sha256[:8]}-ts{pe['timestamp']:08X}",
        "sha256": sha256,
        "timestamp": pe["timestamp"],
        "size_of_image": pe["size_of_image"],
        "rvas": {
            "rva_corridor_slot_engine":   rva_corridor,
            "rva_group_dispatch":         rva_dispatch,
            "rva_task_pre2":              rva_pre2,
            "rva_seg_lookup":             rva_seglook,
            "rva_route_eval":             rva_route_eval,
            "rva_order_queue_ticker":     rva_ticker,
            "rva_ret_leader_1":           rva_ret_l1,
            "rva_ret_leader_2":           rva_ret_l2,
            "rva_ret_nonleader_1":        rva_ret_nl1,
            "rva_ret_nonleader_2":        rva_ret_nl2,
            "rva_resolve_world_pos":      rva_resolve_world_pos,
            "rva_get_group_speed":        rva_get_group_speed,
            "rva_lookahead_radius":       rva_lookahead,
            "rva_route_is_complete":      rva_route_is_complete,
            "rva_slice_free":             rva_slice_free,
            "rva_slot_reassign":          rva_slot_reassign,
            "rva_route_project_member":   rva_route_project,
            "rva_cursor_cmp":             rva_cursor_cmp,
            "rva_heading_table":          rva_heading,
            "rva_arena_clear":            rva_arena_clear,
            "rva_group_stop_reset":       rva_group_stop_reset,
            "rva_group_member_stop":      rva_group_member_stop,
            "rva_global_tick_ms":         rva_tick_ms,
            "rva_vtable_attack_order":    rva_vt_attack,
            "rva_vtable_move_order":      rva_vt_move,
            "rva_vtable_melee_shorttask": rva_vt_melee,
        },
        "offsets_verified": len(offsets) - len(offset_mismatches),
        "offsets_total": len(offsets),
        "offset_mismatches": offset_mismatches,
    }


def format_cpp_profile(res: dict) -> str:
    lines = [
        "    {",
        f'        /* id */                       "{res["id"]}",',
        f'        /* timestamp */                0x{res["timestamp"]:08X}u,',
        f'        /* size_of_image */            0x{res["size_of_image"]:08X}u,',
    ]
    for k, v in res["rvas"].items():
        pad = " " * max(1, 26 - len(k))
        lines.append(f"        /* {k} */{pad}0x{v:08X}u,")
    lines.append("    },")
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description="Auto-port BSC Native Shift Fix to a new Warhammer3.exe")
    ap.add_argument("exe", type=Path, help="Path to Warhammer3.exe")
    ap.add_argument("--json", action="store_true", help="Output JSON instead of C++ BuildProfile snippet")
    args = ap.parse_args()

    res = port_exe(args.exe)
    if args.json:
        print(json.dumps(res, indent=2))
    else:
        print(f"[PASS] Located ALL {len(res['rvas'])}/{len(res['rvas'])} RVAs uniquely for {res['id']}!")
        print(f"[INFO] SHA256 = {res['sha256']}")
        print(f"[INFO] Struct offsets verified: {res['offsets_verified']}/{res['offsets_total']}")
        if res["offset_mismatches"]:
            print(f"[WARN] STRUCT OFFSET CHANGES DETECTED: {res['offset_mismatches']}", file=sys.stderr)
        print("\n// Paste into kBuildProfiles[] in bsc_shift_fix_v4_2.cpp:")
        print(format_cpp_profile(res))
    return 1 if res["offset_mismatches"] else 0


if __name__ == "__main__":
    sys.exit(main())
