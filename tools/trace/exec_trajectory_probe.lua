-- Script de diagnostico puntual: registra event.onmemoryexecute en una
-- LISTA de direcciones candidatas a la vez, para ver -- directo del
-- CPU real, sin pasar por el desensamblador de Ghidra -- cual de ellas
-- ejecuta de verdad el hardware real y en que orden. Usado para
-- investigar 0x0300097e (ver docs/DECISIONS.md 2026-10-22): Ghidra
-- confirma que esa direccion no decodifica como instruccion valida en
-- ningun modo, asi que esto verifica la trayectoria real del CPU en
-- vez de seguir adivinando desde el desensamblado estatico.
--
-- Uso: EmuHawk.exe --chromeless --lua=exec_trajectory_probe.lua rom.gba
-- (ETP_ADDRS: direcciones hex separadas por coma, ETP_FRAMES, ETP_OUT,
-- ETP_INPUTS)

local ADDRS_STR = os.getenv("ETP_ADDRS") or "0x03000578"
local NUM_FRAMES = tonumber(os.getenv("ETP_FRAMES") or "900")
local OUT_PATH = os.getenv("ETP_OUT") or "exec_trajectory_out.txt"
local INPUTS_PATH = os.getenv("ETP_INPUTS")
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

local function get_cycles()
    local ok, v = pcall(function() return emu.totalexecutedcycles() end)
    if ok then return v end
    return nil
end

local hit_log = {}
for addr_str in ADDRS_STR:gmatch("[^,]+") do
    local addr = tonumber(addr_str)
    local function on_hit()
        hit_log[#hit_log + 1] = string.format("HIT 0x%08X frame=%d cycles=%s", addr, emu.framecount(), tostring(get_cycles()))
    end
    local ok, err = pcall(function()
        event.onmemoryexecute(on_hit, addr, "etp_" .. addr_str)
    end)
    logln(string.format("watch 0x%08X ok=%s err=%s", addr, tostring(ok), tostring(err)))
end

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

for _, line in ipairs(hit_log) do
    logln(line)
end
logln(string.format("Fin: %d hits totales en %d frames", #hit_log, NUM_FRAMES))
out:close()
client.exitCode(0)
