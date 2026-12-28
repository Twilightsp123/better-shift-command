# Windows Build & Porting Guide — Better Shift Command v2.0.0

Canonical build, verification, packaging, and cross-version porting instructions for **Better Shift Command v2.0.0** (Windows x64).

## Requirements

- Windows x64
- MinGW-w64 / GCC x64 (`g++` with C++17 & static runtime support)
- Python 3.10+ (standard library only — zero pip dependencies)
- Optional (for Test 1 exact prologue check & cross-version porting): local read-only copy of `Warhammer3.exe`

No Visual Studio, CMake, MASM, or MinHook is required for `v2.0.0`.

## 1. Compile, Test & Package (`zzz_better_shift_command_steam.pack`)

Run from the repository root (PowerShell; keep build outputs outside Git tracking, e.g. `D:\AI_TOOLS\Temp\bsc_build\` or `build_out\`):

```powershell
New-Item -ItemType Directory -Force -Path build_out | Out-Null

# 1. Compile standalone stripped static DLL (~228 KB, imports ONLY KERNEL32.dll + Windows UCRT)
g++ -shared -O2 -s -std=c++17 -Wall -Wextra -Werror -static `
    src/native_shift/bsc_native_shift.cpp -o build_out/bsc_native_shift.dll

# 2. Compile & run standalone offline test suite
#    (257 checks when Warhammer3.exe is available; skips Test 1 cleanly on EXE-free CI runners)
g++ -O2 -std=c++17 -Wall -Wextra -Werror -static `
    src/native_shift/test_offline.cpp -o build_out/test_offline.exe
.\build_out\test_offline.exe

# 3. Verify all 10 DLL exports + PE guard refusal (loads in python.exe, expects rc = -1)
python -B src/native_shift/verify_dll_exports.py build_out/bsc_native_shift.dll

# 4. Build & round-trip verify self-contained Steam PFH5 .pack
python -B src/native_shift/pack_builder/build_native_pack.py `
    build_out/bsc_native_shift.dll build_out/zzz_better_shift_command_steam.pack
```

## 2. Install & Verify in Total War: WARHAMMER III

1. Copy `build_out/zzz_better_shift_command_steam.pack` into `Total War WARHAMMER III\data\`.
2. Enable `zzz_better_shift_command_steam.pack` in the game launcher (no external injector or proxy DLL needed).
3. Enter any battle and verify `Total War WARHAMMER III\bsc_native_shift_boot.log` prints:
   ```text
   [BSC] ACTIVE version=2.0.0-native-1cc5f0d2 rc=0 (6 native hooks enabled)
   ```

## 3. Porting to a Future `Warhammer3.exe` Update (~1 Second)

When Creative Assembly releases a new `Warhammer3.exe`:

```powershell
python -B src/native_shift/tools/port_new_wh3_build.py "D:\path\to\new\Warhammer3.exe"
```

1. Verify `[PASS] Located ALL 26/26 RVAs uniquely` and `[INFO] Struct offsets verified: 10/10`.
   - If any struct offset reports a mismatch, inspect the changed instruction before adding the profile.
2. Append the emitted `BuildProfile` entry to `kBuildProfiles[]` in `src/native_shift/bsc_native_shift.cpp` (keep previous profiles intact for multi-version compatibility).
3. Re-run Step 1 above (compile, offline tests, ABI smoke, PFH5 pack build) and verify `bsc_native_shift_boot.log` in-game.

## Delivery Naming Rules

- Canonical Steam pack filename: **`zzz_better_shift_command_steam.pack`**
- Formal version: clean semantic version (`v2.0.0`, never `RC`/`T1H`/`movevtfix` suffixes)
- Never commit `Warhammer3.exe`, compiled `.dll`, `.exe`, `.pack`, or `__pycache__/` into Git.
