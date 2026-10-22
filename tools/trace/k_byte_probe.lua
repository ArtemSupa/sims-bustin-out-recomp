-- Script de diagnostico puntual (NO parte del harness de Fase 2 normal):
-- hookea 0x08027d54 (func_08027d54, el verdadero "encolador" de eventos
-- que decide, via el byte K en IWRAM 0x3005d9b ([0x3005d90+0xb]), si
-- encola el evento tipo 0xc (el que termina disparando func_0802401c y,
-- rio abajo, la "voz 8") o el tipo 3 (camino distinto) -- ver
-- docs/DECISIONS.md 2026-10-21. Registra el valor REAL de K cada vez
-- que esta funcion se ejecuta en hardware real.
--
-- Uso: EmuHawk.exe --chromeless --lua=k_byte_probe.lua rom.gba
-- (env vars: K_PROBE_OUT, K_PROBE_FRAMES, K_PROBE_INPUTS -- CSV opcional
-- de input real, mismo formato que record_trace.lua, agregado
-- 2026-10-22 para investigar la reaparicion de "voz 8" via el menu de
-- idioma en vez del arranque automatico original)

local NUM_FRAMES = tonumber(os.getenv("K_PROBE_FRAMES") or "600")
local OUT_PATH = os.getenv("K_PROBE_OUT") or "k_byte_probe_out.txt"
local INPUTS_PATH = os.getenv("K_PROBE_INPUTS")
local out = io.open(OUT_PATH, "w")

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

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local hit_count = 0
local function on_hit(addr)
    hit_count = hit_count + 1
    local k = memory.read_u8(0x03005d9b)
    logln(string.format("08027d54 HIT #%d: frame=%d K(0x3005d9b)=%d", hit_count, emu.framecount(), k))
end
local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, 0x08027d54, "k_byte_probe_exec")
end)
logln("onmemoryexecute(0x08027d54) ok=" .. tostring(ok) .. " err=" .. tostring(err))

local write_hits = 0
local function on_write(addr, val)
    write_hits = write_hits + 1
    logln(string.format("WRITE #%d: frame=%d addr=0x%x val=0x%x", write_hits, emu.framecount(), addr, val))
end
local ok2, err2 = pcall(function()
    event.onmemorywrite(on_write, 0x03005d9b, "k_byte_probe_write")
end)
logln("onmemorywrite(0x3005d9b) ok=" .. tostring(ok2) .. " err=" .. tostring(err2))

local snd_hits = 0
local function on_hit_snd(addr)
    snd_hits = snd_hits + 1
    logln(string.format("SND HIT #%d: frame=%d (func_0802401c)", snd_hits, emu.framecount()))
end
local ok3, err3 = pcall(function()
    event.onmemoryexecute(on_hit_snd, 0x0802401c, "k_byte_probe_snd")
end)
logln("onmemoryexecute(0x0802401c) ok=" .. tostring(ok3) .. " err=" .. tostring(err3))

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

logln(string.format("Fin: %d hits en 0x08027d54, %d writes en 0x3005d9b, %d hits en 0x0802401c, en %d frames",
    hit_count, write_hits, snd_hits, NUM_FRAMES))
out:close()
client.exitCode(0)
