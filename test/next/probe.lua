-- The harness's probe: writes variables of the program at set times, and writes a log.
--   PAC_MAP    the link map
--   PAC_POKES  "SECONDS NAME OFFSET VALUE", with ;
--   PAC_LOG    a file for the log: a line for each pass of the rules, and one for each frame
--   PAC_L2     "SECONDS FILE": pages 18 to 27, 32 to 47 and 64 to 71 at that time
--   PAC_KEYS   a file with the keys of each pass, a byte each: 1 left, 2 right, 4 up, 8 down
local pinesy = ...
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, io_space = cpu.spaces["program"], cpu.spaces["io"]
local at = {}
for l in io.lines(os.getenv("PAC_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local function rd(a) return mem:read_u8(a) end
local function word(a) return rd(a) | rd(a + 1) << 8 end
local function hex(a, n) local t = {}; for i = 0, n - 1 do t[#t + 1] = string.format("%02x", rd(a + i)) end return table.concat(t) end

local pokes = {}
for t, n, o, v in (os.getenv("PAC_POKES") or ""):gmatch("([%d.]+) ([%w_]+) (%d+) ([^; ]+)") do
    pokes[#pokes + 1] = { tonumber(t), assert(at[n], n) + tonumber(o), tonumber(v) }
end
local l2_at, l2_file = (os.getenv("PAC_L2") or ""):match("([%d.]+) (.+)")
l2_at = tonumber(l2_at)
local log = os.getenv("PAC_LOG") and io.open(os.getenv("PAC_LOG"), "w")
local keys
if os.getenv("PAC_KEYS") then local f = assert(io.open(os.getenv("PAC_KEYS"), "rb")); keys = f:read("a"); f:close() end

T = {}
-- PAC_PC: seconds. From then on, for a while, where the program is, with its bank in MMU6
local pc_at, pc_n = tonumber(os.getenv("PAC_PC") or ""), 0
if pc_at then
    T.pc = emu.add_machine_frame_notifier(function()
        if m.time:as_double() < pc_at or pc_n > 12 then return end
        pc_n = pc_n + 1
        local sp, t = cpu.state["SP"].value, {}
        for k = 0, 23 do t[#t + 1] = string.format("%04x", rd(sp + 2 * k) | rd(sp + 2 * k + 1) << 8) end
        print("PC " .. table.concat(t, " "))
    end)
end
local frames = 0
if (os.getenv("PAC_60") or "") ~= "" then
    T.sixty = emu.add_machine_frame_notifier(function()
        frames = frames + 1
        if frames ~= 370 then return end        -- NextZXOS is up, the program is not
        io_space:write_u8(0x243b, 5)
        io_space:write_u8(0x253b, io_space:read_u8(0x253b) | 4)
    end)
end
local pass, started = 0, false
T.frame = emu.add_machine_frame_notifier(function()
    local now = m.time:as_double()
    while pokes[1] and now >= pokes[1][1] do
        mem:write_u8(pokes[1][2], pokes[1][3])
        table.remove(pokes, 1)
    end
    if l2_at and now >= l2_at then
        l2_at = nil
        local f = io.open(l2_file, "wb")
        for p = 18, 27 do f:write(pinesy.ram_read(0x40000 + p * 0x2000, 0x2000)) end
        for p = 32, 47 do f:write(pinesy.ram_read(0x40000 + p * 0x2000, 0x2000)) end
        for p = 64, 71 do f:write(pinesy.ram_read(0x40000 + p * 0x2000, 0x2000)) end
        f:close()
    end
    if now < 9 or T.set or not log then return end
    T.set = true
    -- rules_new comes first, then gone_row is 0 at the start of each pass
    T.new = mem:install_write_tap(at.extra_given, at.extra_given, "new", function(_, v)
        if v == 0 then log:write("NEW " .. rd(at.demo) .. "\n"); pass = 0; started = true end
    end)
    T.pass = mem:install_write_tap(at.gone_row, at.gone_row, "pass", function(_, v)
        if v ~= 0 or not started then return end
        log:write(string.format("P %d %d %04x %s %s %04x %02x %02x %02x %02x %04x\n", pass, keys and keys:byte(pass + 1) or 0, word(at.seed),
            hex(at.who, 6 * 23), hex(at.players, 10), word(at.passes), rd(at.mode), rd(at.caught), rd(at.touched), rd(at.turn), word(at.high_score)))
        pass = pass + 1
    end)
    T.ticks = mem:install_write_tap(at.ticks, at.ticks, "ticks", function()
        if started then log:write(string.format("T %.6f %d %d\n", m.time:as_double(), word(at.pictures), rd(at.picture_ready))) end
    end)
    if keys then
        T.keys = io_space:install_read_tap(0, 0xffff, "keys", function(a, v)
            if not started or a & 1 ~= 0 then return end
            local k, b = keys:byte(pass + 1) or 0, 0
            if a == 0xdffe then b = (k & 1) * 2 | (k & 2) >> 1 elseif a == 0xfbfe then b = (k & 4) >> 2 elseif a == 0xfdfe then b = (k & 8) >> 3
            else return end
            return 0xff & ~b
        end)
    end
end)
