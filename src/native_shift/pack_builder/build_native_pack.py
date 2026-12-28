#!/usr/bin/env python3
"""Deterministic PFH5 Mod pack builder & verifier for BSC v2.0.0 Native Shift Fix.

Embeds the standalone static Windows x64 DLL (`bsc_native_shift.dll`, zero MinHook/runtime deps)
inside the canonical Steam pack (`zzz_better_shift_command_steam.pack`) with a pure ~110-line
Lua 5.1 bootstrap loader (zero legacy Lua command reissue or shadow queue).
"""
from __future__ import annotations

import argparse
import hashlib
import re
import struct
import sys
from pathlib import Path

CONTROLLER_PACK_PATH = r"script\battle\mod\better_shift_command.lua"
PAYLOAD_PACK_PATH    = r"script\better_shift_command\bin\bsc_native_shift_win64.lua"
EXPECTED_VERSION_TAG = b"2.0.0-native-1cc5f0d2"
REQUIRED_EXPORTS     = (b"luaopen_bsc_native_shift", b"bsc_v4_install_default")
FORBIDDEN_LUA_TOKENS = ("move_to_position", "attack_unit", "script_unit")


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def verify_dll_pe(dll: bytes) -> None:
    if len(dll) < 512 or dll[:2] != b"MZ":
        raise ValueError("Invalid PE: missing MZ header")
    e_lfanew = struct.unpack_from("<I", dll, 0x3C)[0]
    if e_lfanew + 28 > len(dll) or dll[e_lfanew : e_lfanew + 4] != b"PE\x00\x00":
        raise ValueError("Invalid PE: missing PE signature")
    machine = struct.unpack_from("<H", dll, e_lfanew + 4)[0]
    magic = struct.unpack_from("<H", dll, e_lfanew + 24)[0]
    if machine != 0x8664 or magic != 0x20B:
        raise ValueError(f"Expected PE32+ AMD64 DLL, got machine=0x{machine:X} magic=0x{magic:X}")
    if EXPECTED_VERSION_TAG not in dll:
        raise ValueError(f"Missing expected version tag {EXPECTED_VERSION_TAG!r} in DLL")
    for exp in REQUIRED_EXPORTS:
        if exp not in dll:
            raise ValueError(f"Missing required export symbol {exp!r} in DLL")


def encode_lua_payload(label: str, data: bytes) -> bytes:
    rows = [
        f"-- Better Shift Command v2.0.0 Native Shift Fix payload: {label}",
        f"-- sha256={sha256_hex(data)}",
        f"-- size={len(data)}",
        "return table.concat({",
    ]
    for start in range(0, len(data), 4096):
        chunk = data[start : start + 4096]
        rows.append('"' + "".join(f"\\{b:03d}" for b in chunk) + '",')
    rows.append("})")
    return ("\n".join(rows) + "\n").encode("ascii")


def decode_lua_payload(src: bytes) -> bytes:
    text = src.decode("ascii")
    chunks = re.findall(r'"((?:\\\d{3})*)"', text)
    if not chunks:
        raise ValueError("Failed to find encoded byte chunks in Lua payload")
    out = bytearray()
    for ch in chunks:
        for m in re.finditer(r"\\(\d{3})", ch):
            out.append(int(m.group(1)))
    return bytes(out)


def make_pfh5_pack(files: list[tuple[str, bytes]]) -> bytes:
    index = bytearray()
    seen: set[str] = set()
    for name, raw in files:
        if name in seen or "\x00" in name or name.startswith(("\\", "/")) or ".." in name.split("\\"):
            raise ValueError(f"Invalid or duplicate pack path: {name!r}")
        seen.add(name)
        index += struct.pack("<IB", len(raw), 0) + name.encode("utf-8") + b"\x00"
    header = b"PFH5" + struct.pack("<6I", 3, 0, 0, len(files), len(index), 0)
    return header + bytes(index) + b"".join(raw for _, raw in files)


def parse_pfh5_pack(data: bytes) -> dict[str, bytes]:
    if len(data) < 28 or data[:4] != b"PFH5":
        raise ValueError("Not a PFH5 file")
    flags, depcount, depsize, count, indexsize, _mtime = struct.unpack_from("<6I", data, 4)
    if flags != 3 or depcount != 0 or depsize != 0 or count > 1000:
        raise ValueError(f"Unsupported PFH5 header: flags={flags} dep={depcount} count={count}")
    end = 28 + indexsize
    if end > len(data):
        raise ValueError("PFH5 index exceeds file length")
    pos = 28
    entries: list[tuple[str, int]] = []
    for _ in range(count):
        if pos + 5 > end:
            raise ValueError("Truncated PFH5 index")
        size, flag = struct.unpack_from("<IB", data, pos)
        pos += 5
        z = data.find(b"\x00", pos, end)
        if z < 0 or flag != 0:
            raise ValueError("Invalid PFH5 index entry")
        entries.append((data[pos:z].decode("utf-8"), size))
        pos = z + 1
    if pos != end:
        raise ValueError("PFH5 index length mismatch")
    out: dict[str, bytes] = {}
    for name, size in entries:
        if name in out or pos + size > len(data):
            raise ValueError(f"Truncated PFH5 payload for {name!r}")
        out[name] = data[pos : pos + size]
        pos += size
    if pos != len(data):
        raise ValueError("Trailing bytes after PFH5 payload")
    return out


def build_and_verify(dll_path: Path, loader_template: Path, out_pack: Path) -> None:
    dll_bytes = dll_path.read_bytes()
    verify_dll_pe(dll_bytes)
    dll_sha = sha256_hex(dll_bytes)

    loader_src = loader_template.read_text(encoding="utf-8")
    for bad in FORBIDDEN_LUA_TOKENS:
        if bad in loader_src:
            raise ValueError(f"Forbidden legacy Lua command token {bad!r} found in loader template!")
    if "@@DLL_SIZE@@" not in loader_src or "@@DLL_SHA256@@" not in loader_src:
        raise ValueError("Loader template missing @@DLL_SIZE@@ or @@DLL_SHA256@@ placeholders")
    loader_rendered = (
        loader_src.replace("@@DLL_SIZE@@", str(len(dll_bytes)))
        .replace("@@DLL_SHA256@@", dll_sha)
        .encode("utf-8")
    )
    payload_lua = encode_lua_payload(dll_path.name, dll_bytes)

    pack_bytes = make_pfh5_pack([
        (CONTROLLER_PACK_PATH, loader_rendered),
        (PAYLOAD_PACK_PATH, payload_lua),
    ])
    out_pack.parent.mkdir(parents=True, exist_ok=True)
    out_pack.write_bytes(pack_bytes)

    # Round-trip verification
    parsed = parse_pfh5_pack(out_pack.read_bytes())
    assert set(parsed.keys()) == {CONTROLLER_PACK_PATH, PAYLOAD_PACK_PATH}, "Unexpected pack entries"
    decoded = decode_lua_payload(parsed[PAYLOAD_PACK_PATH])
    assert len(decoded) == len(dll_bytes) and sha256_hex(decoded) == dll_sha, "Decoded DLL digest mismatch!"
    loader_check = parsed[CONTROLLER_PACK_PATH].decode("utf-8")
    assert str(len(dll_bytes)) in loader_check and dll_sha in loader_check, "Loader digest substitution failed"
    for bad in FORBIDDEN_LUA_TOKENS:
        assert bad not in loader_check, f"Forbidden token {bad} leaked into pack loader!"

    pack_sha = sha256_hex(pack_bytes)
    print("[PASS] Built & verified self-contained PFH5 Mod pack!")
    print(f"  pack_path   = {out_pack}")
    print(f"  pack_size   = {len(pack_bytes)} bytes")
    print(f"  pack_sha256 = {pack_sha}")
    print(f"  dll_size    = {len(dll_bytes)} bytes")
    print(f"  dll_sha256  = {dll_sha}")


def main() -> int:
    ap = argparse.ArgumentParser(description="Build & verify BSC v2.0.0 Native Shift PFH5 .pack")
    ap.add_argument("dll", type=Path, help="Path to compiled bsc_native_shift.dll")
    ap.add_argument("output_pack", type=Path, help="Output .pack path (e.g. zzz_better_shift_command_steam.pack)")
    ap.add_argument(
        "--loader",
        type=Path,
        default=Path(__file__).resolve().parent / "better_shift_command_loader.lua",
        help="Path to Lua 5.1 bootstrap loader template",
    )
    args = ap.parse_args()
    build_and_verify(args.dll, args.loader, args.output_pack)
    return 0


if __name__ == "__main__":
    sys.exit(main())
