-- BizHawk probe: what the Saturn core exposes to Lua, and whether the game boots.
-- Run (from the repo root, after mkdir local/oracle/probe):
--   local/tools/BizHawk-2.11.1/EmuHawk.exe "local/<game>.chd" --lua=<abs path of this file>
-- Day 1 only, before the pinned save RAM exists (docs/NEW_PORT.md); every later run goes through run_trace.ps1.
-- Writes local/oracle/probe/ (derived from the game, never committed): domains.txt (memory domain
-- names and sizes), checkpoints.txt (a SHA-256 of work RAM-H at each checkpoint), frame_<n>.png.
-- Exits the emulator when done.

-- BizHawk runs a script with the script's own folder (tools/oracle/) as the current directory and a
-- relative chunk name, so the repository root is two levels up.
local out = "../../local/oracle/probe/" -- created by the caller

local function u32(domain, addr)
    local b = memory.read_bytes_as_array(addr, 4, domain)
    return ((b[1] * 256 + b[2]) * 256 + b[3]) * 256 + b[4]
end

local function main()
local f = assert(io.open(out .. "domains.txt", "w"))
f:write("system\t" .. tostring(emu.getsystemid()) .. "\n")
for _, d in ipairs(memory.getmemorydomainlist()) do
    f:write(string.format("%s\t0x%x\n", d, memory.getmemorydomainsize(d)))
end
f:close()

-- Work RAM-H domain: the first whose size is 1 MiB and whose name mentions "H" work RAM.
local wramh
for _, d in ipairs(memory.getmemorydomainlist()) do
    local n = d:lower()
    if memory.getmemorydomainsize(d) == 0x100000 and (n:find("high") or n:find("wramh") or n:find("work ram h")) then
        wramh = d
    end
end

client.speedmode(800)
local cp = assert(io.open(out .. "checkpoints.txt", "w"))
cp:write("wram_h_domain\t" .. tostring(wramh) .. "\n")
cp:write("frame\twram_h_sha256\n")
for _, frame in ipairs({300, 600, 1200, 1800, 2400, 3600}) do
    while emu.framecount() < frame do
        emu.frameadvance()
    end
    local hash = wramh and memory.hash_region(0, 0x100000, wramh) or "?"
    cp:write(string.format("%d\t%s\n", frame, hash))
    cp:flush()
    client.screenshot(out .. "frame_" .. frame .. ".png")
end
cp:close()
end

local ok, err = pcall(main)
local log = io.open(out .. "result.txt", "w")
if log then
    log:write(ok and "ok\n" or ("error: " .. tostring(err) .. "\n"))
    log:close()
end
print("probe: " .. (ok and "ok" or tostring(err)))
client.exit()
