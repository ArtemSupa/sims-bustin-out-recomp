-- Script de diagnostico puntual: corre una secuencia de input real
-- (confirmar idioma en el menu) y vuelca un rango chico de IWRAM cada
-- N frames, para ver si su contenido cambia en algun momento (indicio
-- de codigo copiado a IWRAM mas tarde en el juego real, mas alla del
-- snapshot original de Fase 1) -- ver docs/DECISIONS.md 2026-10-22,
-- investigacion de 0x0300097e.
--
-- Uso: EmuHawk.exe --chromeless --lua=iwram_range_watch.lua rom.gba
-- (IWRW_START/IWRW_END en hex sin 0x, IWRW_FRAMES, IWRW_OUT, IWRW_INPUTS)

local START_ADDR = tonumber(os.getenv("IWRW_START") or "0x0300097e")
local END_ADDR = tonumber(os.getenv("IWRW_END") or "0x030009b0")
local NUM_FRAMES = tonumber(os.getenv("IWRW_FRAMES") or "900")
local OUT_PATH = os.getenv("IWRW_OUT") or "iwram_range_watch_out.txt"
local INPUTS_PATH = os.getenv("IWRW_INPUTS")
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

local function dump_range(frame)
    local bytes = memory.readbyterange(START_ADDR, END_ADDR - START_ADDR)
    local hex = {}
    for i = 0, (END_ADDR - START_ADDR) - 1 do
        hex[#hex + 1] = string.format("%02x", bytes[i] or 0)
    end
    logln(string.format("frame=%d: %s", frame, table.concat(hex)))
end

local last_dump = nil
for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
    if frame % 10 == 0 then
        local bytes = memory.readbyterange(START_ADDR, END_ADDR - START_ADDR)
        local hex = {}
        for i = 0, (END_ADDR - START_ADDR) - 1 do
            hex[#hex + 1] = string.format("%02x", bytes[i] or 0)
        end
        local joined = table.concat(hex)
        if joined ~= last_dump then
            logln(string.format("frame=%d (CAMBIO): %s", frame, joined))
            last_dump = joined
        end
    end
end

logln("Fin.")
out:close()
client.exitCode(0)
