-- BizHawk oracle trace: one run of the original game from power-on, with optional scripted input.
-- ORACLE_FORMAT names what a pass records (tools/oracle/oracle_cache.py): the cached passes and savestates are keyed
-- on it, not on this file's bytes. Bump it when a change alters a pass's output (the dumps, the logs and their lines,
-- the input or poke semantics; run_trace.ps1's and bizhawk_sync.ps1's pinning likewise), then run
-- `py -I tools/oracle/oracle_cache.py fingerprint`. A comment, a new option off by default or a job folder: no bump.
local ORACLE_FORMAT = 1
-- Started by tools/oracle/run_trace.ps1 (never by hand: it pins the save RAM first). Settings arrive as
-- environment variables:
--   SPE_TRACE_OUT=local/oracle/<name>    folder, created by the caller; relative to the repo root
--   SPE_TRACE_FRAMES=3600                frames to run
--   SPE_TRACE_INPUT=local/oracle/x.inp   optional; lines "<frame> <button>[,<button>...]" (see load_input)
--   SPE_TRACE_DUMPS=300,600,1200         optional; frames whose memories are dumped
--   SPE_TRACE_SHOT_EVERY=300             optional; a screenshot every N frames
--   SPE_TRACE_SCENE=060a001c:4,060aa807:1  optional; the game's own state words (its scene pointer, mode byte...),
--                                        work RAM-H addresses with sizes 1, 2 or 4: scenes.tsv logs each change of
--                                        them together. Find them in the main loop first (docs/NEW_PORT.md);
--                                        Sega Rally's were its main-loop scene pointer and the mode byte it dispatches on.
--   SPE_TRACE_COUNTER=060425d4:4@PREFIX  optional, with SPE_TRACE_SCENE; counters.tsv: the pass counter's changes
--                                        in states starting with PREFIX, keyed per pass for run --input-align
--   SPE_TRACE_COUNTER_PADS=06006610:2,.. optional; the buttons each pass latched, as columns of counters.tsv
--   SPE_TRACE_WATCH=060a8c61:1,...       optional; watch.tsv logs each change of each value on its own
--   SPE_TRACE_INJECT=<first>-<last>:<file>[;...]  optional; memory written every frame (tools/oracle/vdp1probe.py)
--   SPE_TRACE_LOAD_STATE=local/oracle/states/<name>  optional; start from that savestate (<name>.State) instead
--                                        of power-on (tools/oracle/states.py picks a valid one). Its frame count
--                                        comes with it, so input and dumps keep their absolute frames; hashes.tsv
--                                        starts with the state's <name>.hashes.tsv, and scenes.tsv with its
--                                        <name>.scenes.tsv when <name>.scene.txt holds the same SPE_TRACE_SCENE
--   SPE_TRACE_SAVE_STATE=<frame>:local/oracle/states/<name>  optional; save a savestate at that frame, with the
--                                        three side files above
-- Writes into the out folder (derived from the game, never committed):
--   scenes.tsv    frame, old, new: each change of the SPE_TRACE_SCENE words
--   watch.tsv     frame, address, value (hex): each change of a watched value
--   hashes.tsv    every 60 frames: frame, SHA-256 of Work RAM-H and of Work RAM-L
--   wramh_<frame>.bin / wraml_<frame>.bin at the dump frames (Saturn byte order), with vdp1_, vdp1fb_, vdp2_
--                 and cram_<frame>.bin (VDP1 RAM and framebuffer, VDP2 RAM and colour RAM) and dump_<frame>.png
--                 plus dump_<frame+1>.png screenshots
--   shot_<frame>.png  every SPE_TRACE_SHOT_EVERY frames
--   buttons.txt   the joypad button names this core accepts
--   result.txt    ok / error
-- Input is applied with joypad.set each frame, so a run is a pure function of the input file: running it twice must
-- give identical hashes (the determinism control; make it once per new game).
-- Stratos's tools/oracle/trace.lua also lines an input script up with game events (a port recording played in step
-- with the port's scenes) and logs Sega Rally's race counter and car objects: bring such parts over per game.

local root = "../../"  -- BizHawk runs scripts with their own folder (tools/oracle/) as the current directory
local function env(name, default)
    local v = os.getenv(name)
    if v == nil or v == "" then return default end
    return v
end

local out = root .. env("SPE_TRACE_OUT", "local/oracle/trace") .. "/"
local frames = tonumber(env("SPE_TRACE_FRAMES", "3600"))
local input_path = env("SPE_TRACE_INPUT", nil)
local shot_every = tonumber(env("SPE_TRACE_SHOT_EVERY", "0"))
local dumps = {}
for n in string.gmatch(env("SPE_TRACE_DUMPS", ""), "%d+") do dumps[tonumber(n)] = true end

-- Probe injection (tools/oracle/vdp1probe.py): "<first>-<last>:<file>[;...]", files relative to the repo root.
-- Every frame from first to last the file's chunks are written (after the frame, before its dumps): a 4-byte
-- big-endian address (bit 31 set: Work RAM High, else VDP1 RAM), a 4-byte length, the bytes.
local injects = {}
for a, b, path in string.gmatch(env("SPE_TRACE_INJECT", ""), "(%d+)-(%d+):([^;]+)") do
    local f = assert(io.open(root .. path, "rb"))
    local data = f:read("*a")
    f:close()
    local chunks = {}
    local p = 1
    while p + 8 <= #data do
        local b1, b2, b3, b4, l1, l2, l3, l4 = string.byte(data, p, p + 7)
        local addr = ((b1 * 256 + b2) * 256 + b3) * 256 + b4
        local len = ((l1 * 256 + l2) * 256 + l3) * 256 + l4
        local bytes = {}
        for i = 1, len do bytes[i] = string.byte(data, p + 7 + i) end
        local domain = "VDP1 Ram"
        if addr >= 0x80000000 then
            domain = "Work Ram High"
            addr = addr - 0x80000000
        end
        chunks[#chunks + 1] = {addr = addr, bytes = bytes, domain = domain}
        p = p + 8 + len
    end
    injects[#injects + 1] = {first = tonumber(a), last = tonumber(b), chunks = chunks}
end

local H, L = "Work Ram High", "Work Ram Low"
local shot_next = nil

local function u32(domain, addr)
    local b = memory.read_bytes_as_array(addr, 4, domain)
    return ((b[1] * 256 + b[2]) * 256 + b[3]) * 256 + b[4]
end

-- A work RAM-H value of `size` bytes (1, 2 or 4) at a Saturn address (0x06xxxxxx).
local function read_h(addr, size)
    local o = addr & 0xFFFFF
    if size == 1 then return memory.read_u8(o, H) end
    if size == 2 then return memory.read_u16_be(o, H) end
    return u32(H, o)
end

local function s32(v) if v >= 0x80000000 then return v - 0x100000000 end return v end

-- Autopilot for the player's car (after Hornet's; SPE_TRACE_AUTOPILOT="look=3,dead=0.03,..." or "on"): while scene
-- step 0x06006204 is 5 (the race) and the race phase 0x0600677C is 0 (racing), it holds the accelerator (B) and
-- steers (Left / Right) towards the course's centre line `look` segments ahead of the car's segment, offset `lane`
-- units to the side (positive: right of the direction of travel). Touring Car's course table is at 0x0605D000, 0x30
-- bytes a segment: words 8, 9 the centre point (x, z), 10, 11 its forward unit vector (16.16), words 0-3 / 4-7 the
-- same for the two road edges; the rows end where the forward vector stops being a unit vector (300 on Country
-- Circuit). It is armed when the countdown (phase 3) or a round's rolling start (phase 2) is seen in step 5, so the
-- loads before the grid (phase also 0) get no presses. The player's body is *0x060464CC: x +0, z +8, segment +0x58 (halfword). The heading is the car's
-- movement over the last 4 frames; steering is PD on the bearing error (kd); it lifts off when the centre line turns
-- more than `curv` radians over the `cl` segments ahead and the car moves faster than `vlift` (units a frame,
-- 16.16), and brakes (A) above `vbrake`; far off the line (|err| > lift) it lifts as well. `sign` picks which
-- button turns which way. The presses go to autopilot.inp (input-script format), so a later run, the port and the
-- gates replay them with no autopilot; autopilot.tsv logs the car every 2 frames.
-- `p2=1` (VS RACE) drives player 2 too, with the same tuning and its own state: its car is slot 1 of the eight 0xF8-byte
-- slots at 0x060464CC (body pointer *0x060465C4; port run vsp), its buttons "P2 ...", its log autopilot2.tsv.
local autopilot = nil
do
    local spec = os.getenv("SPE_TRACE_AUTOPILOT")
    if spec and spec ~= "" then
        autopilot = {sign = 1, look = 3, lane = 0, dead = 0.03, kd = 1.0, lift = 0.7, cl = 5, curv = 0.5,
                     vlift = 2.2, vbrake = 99, apex = 0, p2 = 0, runs = {}, done = {}, n = nil}
        for k, v in spec:gmatch("(%w+)=([^,]+)") do autopilot[k] = tonumber(v) end
        autopilot.players = {{slot = 0, prefix = "P1 ", log = "autopilot.tsv", hist = {}, errs = {}}}
        if autopilot.p2 ~= 0 then
            autopilot.players[2] = {slot = 1, prefix = "P2 ", log = "autopilot2.tsv", hist = {}, errs = {}}
        end
    end
end

local function course_rows()
    -- The rows end where the centre's forward vector stops being a unit vector.
    local n = 0
    while n < 4000 do
        local r = 0x0605d000 + n * 0x30
        local fx, fz = s32(read_h(r + 40, 4)) / 65536, s32(read_h(r + 44, 4)) / 65536
        if math.abs(math.sqrt(fx * fx + fz * fz) - 1) > 0.02 then break end
        n = n + 1
    end
    return n
end

local function autopilot_step(f, pl)
    local ap = autopilot
    local pre = pl.prefix
    -- Armed by the countdown (phase 3) or a rolling start (phase 2, the rounds): the phase word is 0 before the grid
    -- too.
    local step, phase = read_h(0x06006204, 4), read_h(0x0600677c, 4)
    if step ~= 5 then pl.armed = false end
    if step == 5 and (phase == 3 or phase == 2) then pl.armed = true end
    if not pl.armed or phase ~= 0 then
        pl.hist, pl.errs, ap.n = {}, {}, nil
        return {}, nil
    end
    ap.n = ap.n or course_rows()
    local n = ap.n
    if n < 3 then return {}, nil end
    local obj = read_h(0x060464cc + 0xf8 * pl.slot, 4)
    if obj < 0x06000000 or obj >= 0x06100000 then return {}, nil end
    local x, z = s32(read_h(obj, 4)) / 65536, s32(read_h(obj + 8, 4)) / 65536
    local seg = read_h(obj + 0x58, 2)
    local function row(s, w)
        return s32(read_h(0x0605d000 + (s % n) * 0x30 + w * 4, 4)) / 65536
    end
    local s = seg + ap.look
    -- The target: the centre point of segment s, `lane` units to the right of its forward vector (fx, fz), plus
    -- `apex` units a radian of the centre line's signed turn from s to s + cl (towards the bend's inside when apex
    -- has the right sign), within ±8 units (the road edges are at ±10).
    local fx, fz = row(s, 10), row(s, 11)
    local lane = ap.lane
    if ap.apex ~= 0 then
        local gx, gz = row(s + ap.cl, 10), row(s + ap.cl, 11)
        lane = math.max(-8, math.min(8, lane + ap.apex * math.atan(fx * gz - fz * gx, fx * gx + fz * gz)))
    end
    local tx, tz = row(s, 8) - fz * lane, row(s, 9) + fx * lane
    local hist = pl.hist
    hist[#hist + 1] = {x, z}
    if #hist > 5 then table.remove(hist, 1) end
    local vx, vz = x - hist[1][1], z - hist[1][2]
    local speed = math.sqrt(vx * vx + vz * vz) / math.max(1, #hist - 1)
    local B, A, R, Lb = pre .. "B", pre .. "A", pre .. "Right", pre .. "Left"
    local buttons = {[B] = true}
    local err, bend = 0, 0
    if speed > 0.02 then
        local dx, dz = tx - x, tz - z
        err = math.atan(vx * dz - vz * dx, vx * dx + vz * dz)
        local e = err + ap.kd * (err - (pl.last_err or err))
        table.insert(pl.errs, err)
        if #pl.errs > 4 then pl.last_err = table.remove(pl.errs, 1) end
        if e * ap.sign > ap.dead then buttons[R] = true
        elseif e * ap.sign < -ap.dead then buttons[Lb] = true end
        local ax, az = row(seg + 1, 10), row(seg + 1, 11)
        local bx, bz = row(seg + 1 + ap.cl, 10), row(seg + 1 + ap.cl, 11)
        bend = math.abs(math.atan(ax * bz - az * bx, ax * bx + az * bz))
        if bend > ap.curv and speed > ap.vlift then buttons[B] = nil end
        if bend > ap.curv and speed > ap.vbrake then buttons[A] = true end
        if math.abs(err) > ap.lift then buttons[B] = nil end
    end
    -- The car's offset from the centre line at its own segment (positive: right).
    local cx, cz, cfx, cfz = row(seg, 8), row(seg, 9), row(seg, 10), row(seg, 11)
    local off = -(x - cx) * cfz + (z - cz) * cfx
    local line = string.format("%d\t%d\t%d\t%.2f\t%.2f\t%.3f\t%.2f\t%.2f\t%.3f\t%s\n", f, seg,
        read_h(obj + 0x5a, 2), x, z, speed, off, bend, err,
        (buttons[R] and "R" or (buttons[Lb] and "L" or "-")) ..
        (buttons[B] and "B" or "") .. (buttons[A] and "A" or ""))
    return buttons, line
end

-- Adds frame f's autopilot buttons to the ranges per button (for autopilot.inp).
local function autopilot_record(f, buttons)
    for name, _ in pairs(buttons) do
        local r = autopilot.runs[name]
        if r and r.last == f - 1 then r.last = f
        else
            if r then table.insert(autopilot.done, {r.first, r.last, name}) end
            autopilot.runs[name] = {first = f, last = f}
        end
    end
end

local function autopilot_write()
    local done = autopilot.done
    for name, r in pairs(autopilot.runs) do done[#done + 1] = {r.first, r.last, name} end
    table.sort(done, function(a, b) return a[1] < b[1] or (a[1] == b[1] and a[3] < b[3]) end)
    local fo = assert(io.open(out .. "autopilot.inp", "w"))
    for _, d in ipairs(done) do
        local name = d[3]:gsub(" ", "_")
        if d[1] == d[2] then fo:write(string.format("%d %s\n", d[1], name))
        else fo:write(string.format("%d-%d %s\n", d[1], d[2], name)) end
    end
    fo:close()
end

-- "addr:size,..." -> {{addr, size}, ...}
local function parse_words(list)
    local words = {}
    for item in list:gmatch("[^,]+") do
        local a, s = item:match("^(%x+):(%d)$")
        assert(a, "bad address:size item " .. item)
        words[#words + 1] = {addr = tonumber(a, 16), size = tonumber(s), last = nil}
    end
    return words
end

local function dump(domain, path)
    local f = assert(io.open(path, "wb"))
    local size = memory.getmemorydomainsize(domain)
    local chunk = 0x10000
    for base = 0, size - 1, chunk do
        local bytes = memory.read_bytes_as_array(base, chunk, domain)
        local parts = {}
        for i = 1, chunk, 4096 do
            parts[#parts + 1] = string.char(table.unpack(bytes, i, math.min(i + 4095, chunk)))
        end
        f:write(table.concat(parts))
    end
    f:close()
end

local function load_input(path)
    local by_frame = {}
    if not path then return by_frame end
    local f = assert(io.open(root .. path, "r"))
    for line in f:lines() do
        -- "<frame> <buttons>", "<first>-<last> <buttons>" or "<first>-<last>/<period>x<hold> <buttons>"
        -- (from first to last, every period frames, held for hold frames). '#' starts a comment. Button names as
        -- buttons.txt lists them, with "_" for a space (P1_Start).
        line = line:gsub("#.*", "")
        local a, b, period, hold, buttons = line:match("^%s*(%d+)-(%d+)/(%d+)x(%d+)%s+(%S+)")
        if not a then
            a, b, buttons = line:match("^%s*(%d+)-(%d+)%s+(%S+)")
            period, hold = nil, nil
        end
        if not a then
            a, buttons = line:match("^%s*(%d+)%s+(%S+)")
            b = a
        end
        if a then
            local set = {}
            for name in buttons:gmatch("[^,]+") do set[(name:gsub("_", " "))] = true end
            a, b = tonumber(a), tonumber(b)
            period, hold = tonumber(period or 1), tonumber(hold or 1)
            for f = a, b do
                if (f - a) % period < hold then
                    local cur = by_frame[f] or {}
                    for k, _ in pairs(set) do cur[k] = true end
                    by_frame[f] = cur
                end
            end
        end
    end
    f:close()
    return by_frame
end

local function main()
    local input = load_input(input_path)
    local bf = assert(io.open(out .. "buttons.txt", "w"))
    local names = {}
    for k, _ in pairs(joypad.get()) do names[#names + 1] = k end
    table.sort(names)
    for _, k in ipairs(names) do bf:write(k .. "\n") end
    bf:close()

    client.speedmode(6400)
    if client.invisibleemulation then client.invisibleemulation(true) end
    local scene_list = env("SPE_TRACE_SCENE", "")
    local load_state = env("SPE_TRACE_LOAD_STATE", nil)
    local save_frame, save_state = env("SPE_TRACE_SAVE_STATE", ""):match("^(%d+):(.+)$")
    save_frame = tonumber(save_frame)
    local function read_file(path)
        local f = io.open(path, "r")
        if not f then return nil end
        local s = f:read("*a")
        f:close()
        return s
    end
    local hashes = assert(io.open(out .. "hashes.tsv", "w"))
    local scene_words = parse_words(scene_list)
    local scenes, last_scene = nil, nil
    if #scene_words > 0 then
        scenes = assert(io.open(out .. "scenes.tsv", "w"))
    end
    local prior_hashes, prior_scenes = nil, nil
    if load_state then
        assert(savestate.load(root .. load_state .. ".State"), "cannot load " .. load_state)
        prior_hashes = read_file(root .. load_state .. ".hashes.tsv")
        if scenes and read_file(root .. load_state .. ".scene.txt") == scene_list then
            prior_scenes = read_file(root .. load_state .. ".scenes.tsv")
        end
    end
    hashes:write(prior_hashes or "frame\twram_h_sha256\twram_l_sha256\n")
    if scenes then
        scenes:write(prior_scenes or "frame\told\tnew\n")
        if prior_scenes then
            -- Carry on from the state's last logged scene, as a run from power-on would.
            for new in prior_scenes:gmatch("[^\t\n]+\t[^\t\n]+\t([^\t\n]+)\n") do last_scene = new end
        end
    end
    -- counters.tsv (SPE_TRACE_COUNTER=060425d4:4@<state prefix>): each change of the game's pass counter while the
    -- scene state starts with the prefix, keyed "pass@<value hex>", as supra run --counter writes it; run
    -- --input-align re-anchors on these, pass by pass (docs/debts B0008). From a savestate the log starts there.
    local counter_spec = env("SPE_TRACE_COUNTER", "")
    local counter_word, counter_prefix = nil, ""
    local counters, counter_last = nil, nil
    -- SPE_TRACE_COUNTER_PADS=06006610:2,06006612:2: the buttons each pass latched (Supra: the held words the pad read
    -- 0x060219CC writes before the counter steps), one column each after the key; run --input-align plays them at
    -- the port's matching pass.
    local counter_pads = parse_words(env("SPE_TRACE_COUNTER_PADS", ""))
    if counter_spec ~= "" and scenes then
        local word, prefix = counter_spec:match("^([^@]+)@?(.*)$")
        counter_word = parse_words(word)[1]
        counter_prefix = prefix or ""
        counters = assert(io.open(out .. "counters.tsv", "w"))
        counters:write("frame\tkey\n")
        counter_last = read_h(counter_word.addr, counter_word.size)
    end
    -- SPE_TRACE_POKE=STATE=ADDR:SIZE=VALUE;...: when the run first enters scene state STATE (as scenes.tsv writes it),
    -- the work RAM-H word is set, as supra run --poke-at does on the port's side. A replay-layer shortcut on both
    -- sides at once (the unlock bytes 0x06004E14..17 for the bonus content gates, as a won Championship would leave
    -- them), never a stand-in for a difference.
    -- The item "debug-win" (run_trace.ps1 -DebugWin adds it): each race won at the player's first finish-line crossing,
    -- as supra run --debug-win 1 does (src/app/debug_win.h, D0007). A debug shortcut, never in the plain gates.
    local pokes = {}
    local debug_win = nil
    for item in env("SPE_TRACE_POKE", ""):gmatch("[^;]+") do
        if item == "debug-win" then
            debug_win = {last = 0}
        else
            local st, a, s, v = item:match("^([^=]+)=(%x+):(%d)=(%w+)$")
            assert(st, "bad poke " .. item)
            pokes[#pokes + 1] = {state = st, addr = tonumber(a, 16), size = tonumber(s), value = tonumber(v), done = false}
        end
    end
    local watches = parse_words(env("SPE_TRACE_WATCH", ""))
    local watch = nil
    if #watches > 0 then
        watch = assert(io.open(out .. "watch.tsv", "w"))
        watch:write("frame\taddress\tvalue\n")
    end
    if autopilot then
        for _, pl in ipairs(autopilot.players) do
            pl.file = assert(io.open(out .. pl.log, "w"))
            pl.file:write("frame\tsegment\tsegments\tx\tz\tspeed\toffset\tbend\terr\tpad\n")
        end
    end
    while emu.framecount() < frames do
        local f = emu.framecount()
        local pad = input[f]
        if autopilot then
            for _, pl in ipairs(autopilot.players) do
                local ab, line = autopilot_step(f, pl)
                if next(ab) then
                    local merged = {}
                    for k, _ in pairs(pad or {}) do merged[k] = true end
                    for k, _ in pairs(ab) do merged[k] = true end
                    pad = merged
                    autopilot_record(f, ab)
                end
                if line and f % 2 == 0 then pl.file:write(line) end
            end
        end
        if pad then joypad.set(pad) end  -- names carry their "P1 " prefix: no controller argument
        emu.frameadvance()
        f = emu.framecount()
        for _, inj in ipairs(injects) do
            if f >= inj.first and f <= inj.last then
                for _, c in ipairs(inj.chunks) do memory.write_bytes_as_array(c.addr, c.bytes, c.domain) end
            end
        end
        if debug_win then
            -- The port's app/debug_win.h, word for word (D0007): at the end of lap 1 of a race longer than one lap,
            -- the player's course distance (drive object +0x92, car record +0x5A) moved on by the laps left, so the
            -- game's own finish path runs next pass with the player first.
            local step, phase = read_h(0x06006204, 4), read_h(0x0600677c, 4)
            local lap, laps = read_h(0x060066a0, 4), read_h(0x060066a8, 4)
            local fire = step == 5 and phase == 0 and laps > 1 and debug_win.last == 0 and lap == 1
            debug_win.last = step == 5 and lap or 0
            local car = read_h(0x060464cc, 4)
            if fire and car >= 0x06000000 and car < 0x06100000 then
                local move = 300 * (laps - 1)
                if read_h(0x06006b84, 4) ~= 0 then move = -move end
                for _, a in ipairs({0x060464cc + 0x92, car + 0x5a}) do
                    memory.write_u16_be(a & 0xFFFFF, (read_h(a, 2) + move) & 0xFFFF, H)
                end
            end
        end
        if scenes then
            local parts = {}
            for _, w in ipairs(scene_words) do
                parts[#parts + 1] = string.format("%0" .. (w.size * 2) .. "x", read_h(w.addr, w.size))
            end
            local scene = table.concat(parts, "/")
            if scene ~= last_scene then
                scenes:write(string.format("%d\t%s\t%s\n", f, last_scene or "-", scene))
                scenes:flush()
                last_scene = scene
                for _, p in ipairs(pokes) do
                    if not p.done and p.state == scene then
                        p.done = true
                        local o = p.addr & 0xFFFFF
                        if p.size == 1 then memory.write_u8(o, p.value, H)
                        elseif p.size == 2 then memory.write_u16_be(o, p.value, H)
                        else memory.write_u32_be(o, p.value, H) end
                    end
                end
            end
            if counters then
                local v = read_h(counter_word.addr, counter_word.size)
                if v ~= counter_last and scene:sub(1, #counter_prefix) == counter_prefix then
                    local held = {}
                    for i, w in ipairs(counter_pads) do
                        held[i] = string.format("\t%04x", read_h(w.addr, w.size))
                    end
                    counters:write(string.format("%d\tpass@%x%s\n", f, v, table.concat(held)))
                end
                counter_last = v
            end
        end
        for _, w in ipairs(watches) do
            local v = read_h(w.addr, w.size)
            if v ~= w.last then
                watch:write(string.format("%d\t%08x\t%x\n", f, w.addr, v))
                w.last = v
            end
        end
        if shot_every > 0 and f % shot_every == 0 then client.screenshot(out .. string.format("shot_%05d.png", f)) end
        if f % 60 == 0 then
            hashes:write(string.format("%d\t%s\t%s\n", f, memory.hash_region(0, 0x100000, H),
                memory.hash_region(0, 0x100000, L)))
        end
        if dumps[f] then
            dump(H, out .. string.format("wramh_%d.bin", f))
            dump(L, out .. string.format("wraml_%d.bin", f))
            -- Video memory for renderer checks, with the screenshot of this frame and of the next. The VDP2 state
            -- dumped at f is what dump_<f+1>.png shows (Stratos D0002 "Presentation phase").
            dump("VDP1 Ram", out .. string.format("vdp1_%d.bin", f))
            dump("VDP1 Framebuffer", out .. string.format("vdp1fb_%d.bin", f))
            dump("VDP2 Ram", out .. string.format("vdp2_%d.bin", f))
            dump("VDP2 CRam", out .. string.format("cram_%d.bin", f))
            client.screenshot(out .. string.format("dump_%d.png", f))
            shot_next = f + 1
        elseif shot_next == f then
            client.screenshot(out .. string.format("dump_%d.png", f))
        end
        if save_frame == f then
            savestate.save(root .. save_state .. ".State")
            hashes:flush()
            local function write_file(path, s)
                local w = assert(io.open(path, "w"))
                w:write(s)
                w:close()
            end
            write_file(root .. save_state .. ".hashes.tsv", read_file(out .. "hashes.tsv"))
            write_file(root .. save_state .. ".scene.txt", scene_list)
            if scenes then
                scenes:flush()
                write_file(root .. save_state .. ".scenes.tsv", read_file(out .. "scenes.tsv"))
            end
        end
    end
    if scenes then scenes:close() end
    if counters then counters:close() end
    if watch then watch:close() end
    if autopilot then
        for _, pl in ipairs(autopilot.players) do pl.file:close() end
        autopilot_write()
    end
    hashes:close()
end

local ok, err = pcall(main)
local log = io.open(out .. "result.txt", "w")
if log then
    log:write(ok and "ok\n" or ("error: " .. tostring(err) .. "\n"))
    log:close()
end
client.exit()
