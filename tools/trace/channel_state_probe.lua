-- Script de diagnostico puntual: lee el struct de canal de audio real
-- en EWRAM 0x020008b4 (bytes +0x1e..+0x21, el "indice de voz" usado
-- por el mixer para despachar a un handler) cada vez que
-- func_0802401c (el handler de input/sonido del menu) ejecuta, para
-- comparar contra el mismo valor que ya medimos en nuestro propio
-- modelo -- ver docs/DECISIONS.md 2026-10-22, reaparicion de "voz 8".
--
-- Uso: EmuHawk.exe --chromeless --lua=channel_state_probe.lua rom.gba
-- (env vars: CSP_OUT, CSP_FRAMES, CSP_INPUTS, CSP_ADDR)

local NUM_FRAMES = tonumber(os.getenv("CSP_FRAMES") or "900")
local OUT_PATH = os.getenv("CSP_OUT") or "channel_state_probe_out.txt"
local INPUTS_PATH = os.getenv("CSP_INPUTS")
local CHAN_ADDR = tonumber(os.getenv("CSP_ADDR") or "0x020008b4")
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

local BUTTON_NAMES = { "Up", "Down", "Left", "Right", "A", "B", "L", "R", "Select", "Start" }
local function read_inputs(path)
    local inputs = {}
    if not path or path == "" then return inputs end
    local f = io.open(path, "r")
    if not f then error("No se pudo abrir inputs: " .. path) end
    f:read("*l")
    for line in f:lines() do
        local fields = {}
        for field in line:gmatch("[^,]+") do fields[#fields + 1] = field end
        local frame = tonumber(fields[1])
        local buttons = {}
        for i, name in ipairs(BUTTON_NAMES) do
            buttons[name] = fields[i + 1] == "1"
        end
        inputs[frame] = buttons
    end
    f:close()
    return inputs
end
local inputs = read_inputs(INPUTS_PATH)

memory.usememorydomain("System Bus")

local hit_count = 0
local function on_hit()
    hit_count = hit_count + 1
    local b2 = memory.read_u8(CHAN_ADDR + 0x2)
    local b1e = memory.read_u8(CHAN_ADDR + 0x1e)
    local b1f = memory.read_u8(CHAN_ADDR + 0x1f)
    local b20 = memory.read_u8(CHAN_ADDR + 0x20)
    local b21 = memory.read_u8(CHAN_ADDR + 0x21)
    logln(string.format("HIT #%d frame=%d: [+0x2]=0x%02x [+0x1e]=0x%02x [+0x1f]=0x%02x [+0x20]=0x%02x [+0x21]=0x%02x",
        hit_count, emu.framecount(), b2, b1e, b1f, b20, b21))
end
local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, 0x0802401c, "csp_0802401c")
end)
logln("watch 0x0802401c ok=" .. tostring(ok) .. " err=" .. tostring(err))

local hit8 = 0
local function on_hit_8() hit8 = hit8 + 1 end
local ok2 = pcall(function()
    event.onmemoryexecute(on_hit_8, 0x030009b0, "csp_030009b0")
end)

-- Watch de ESCRITURA real sobre todo el struct de 0x2c bytes (stride
-- real del pool, confirmado en generated/func_03000094.c) -- no solo
-- lectura puntual, para ver CUANDO (si acaso) el hardware real escribe
-- algo ahi, no solo si queda en 0 en los puntos ya muestreados.
local write_log = {}
local function on_any_write(addr, val)
    write_log[#write_log + 1] = string.format("WRITE frame=%d addr=0x%x val=0x%x", emu.framecount(), addr, val)
end
for off = 0, 0x2b do
    pcall(function()
        event.onmemorywrite(on_any_write, CHAN_ADDR + off, "csp_write_" .. tostring(off))
    end)
end

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

for _, line in ipairs(write_log) do
    logln(line)
end
logln(string.format("Fin: %d hits en 0x0802401c, %d hits en 0x030009b0, %d escrituras reales al struct, en %d frames",
    hit_count, hit8, #write_log, NUM_FRAMES))
out:close()
client.exitCode(0)
