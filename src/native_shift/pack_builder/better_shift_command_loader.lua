-- Better Shift Command (BSC) v2.0.0 — Pure Native Shift Fix Loader
-- Zero Lua command re-issue, zero shadow queue, zero order arbitration.
-- Materializes & loads the exact-build-guarded Windows x64 native DLL via package.loadlib.

local function bsc_boot()
    local TAG = "[BSC] "
    local DLL_PATH = ".\\bsc_native_shift.dll"
    local PAYLOAD_VPATH = "/script/better_shift_command/bin/bsc_native_shift_win64.lua"
    local EXPECTED_SIZE = @@DLL_SIZE@@
    local EXPECTED_SHA256 = "@@DLL_SHA256@@"

    local function log(msg)
        local line = TAG .. tostring(msg)
        if type(out) == "function" then
            pcall(out, line)
        end
        if type(io) == "table" and type(io.open) == "function" then
            pcall(function()
                local f = io.open(".\\bsc_native_shift_boot.log", "a")
                if f then
                    f:write(line .. "\n")
                    f:close()
                end
            end)
        end
    end

    if _VERSION ~= "Lua 5.1" then
        log("SKIP wrong_lua_version=" .. tostring(_VERSION))
        return
    end
    if type(package) ~= "table" or type(package.loadlib) ~= "function" then
        log("ERROR package.loadlib unavailable")
        return
    end
    if type(io) ~= "table" or type(io.open) ~= "function" then
        log("ERROR io.open unavailable")
        return
    end
    if type(loadfile) ~= "function" then
        log("ERROR loadfile unavailable")
        return
    end

    -- 1. Decode embedded DLL payload from PFH5 pack virtual filesystem
    local chunk, cerr = loadfile(PAYLOAD_VPATH)
    if type(chunk) ~= "function" then
        log("ERROR loadfile_payload " .. tostring(cerr))
        return
    end
    local dok, payload = pcall(chunk)
    if not dok or type(payload) ~= "string" then
        log("ERROR decode_payload " .. tostring(payload))
        return
    end
    if #payload ~= EXPECTED_SIZE then
        log("ERROR payload_size got=" .. tostring(#payload) .. " expected=" .. tostring(EXPECTED_SIZE))
        return
    end

    -- 2. Materialize DLL to game directory ONLY if missing or byte-different
    --    (avoids file-lock errors across consecutive battles when DLL is pinned in process)
    local function read_all(path)
        local f = io.open(path, "rb")
        if not f then return nil end
        local d = f:read("*a")
        f:close()
        return d
    end

    local existing = read_all(DLL_PATH)
    if existing ~= payload then
        local f, werr = io.open(DLL_PATH, "wb")
        if not f then
            log("ERROR write_open " .. tostring(werr))
            return
        end
        local wok, wres = pcall(function() f:write(payload) end)
        f:close()
        if not wok then
            log("ERROR write_data " .. tostring(wres))
            return
        end
        if read_all(DLL_PATH) ~= payload then
            log("ERROR verify_exact_bytes failed")
            return
        end
        log("DLL materialized size=" .. tostring(#payload) .. " sha256=" .. EXPECTED_SHA256)
    end

    -- 3. Load native Lua 5.1 C-module and install exact-build-guarded 6 hooks
    local lok, loader, lerr = pcall(package.loadlib, DLL_PATH, "luaopen_bsc_native_shift")
    if not lok or type(loader) ~= "function" then
        log("ERROR package.loadlib " .. tostring(lerr or loader))
        return
    end
    local mok, native = pcall(loader)
    if not mok or type(native) ~= "table" then
        log("ERROR luaopen_bsc_native_shift " .. tostring(native))
        return
    end

    _G.BSC_NATIVE = native
    local ver = (type(native.version) == "function") and native.version() or "unknown"
    local rc = native.install()
    if rc == 0 then
        log("ACTIVE version=" .. tostring(ver) .. " rc=0 (6 native hooks enabled)")
    else
        log("GUARD_REFUSED version=" .. tostring(ver) .. " rc=" .. tostring(rc) .. " (game build mismatch; vanilla preserved)")
    end
end

local ok, err = xpcall(bsc_boot, function(e)
    if type(debug) == "table" and type(debug.traceback) == "function" then
        return debug.traceback(e, 2)
    end
    return tostring(e)
end)
if not ok and type(out) == "function" then
    pcall(out, "[BSC] FATAL " .. tostring(err))
end
