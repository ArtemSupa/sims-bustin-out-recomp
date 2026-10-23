-- Cuenta cuantas veces corrio el secuenciador de audio real
-- (func_03001080) hasta la PRIMERA ejecucion real de func_0802401c (el
-- handler de "A presionada" ya confirmado identico en ambos lados) --
-- ver docs/DECISIONS.md 2026-10-23: si hardware real acumulo MENOS
-- llamadas al secuenciador para el mismo punto, explicaria por que su
-- canal recien asignado no esta tan "avanzado" en su buffer como el
-- nuestro en el momento del crash.
--
-- Uso: EmuHawk.exe --chromeless --lua=seq_call_count_probe.lua rom.gba
-- (env vars: SCC_OUT, SCC_FRAMES, SCC_INPUTS)

local NUM_FRAMES = tonumber(os.getenv("SCC_FRAMES") or "70")
local OUT_PATH = os.getenv("SCC_OUT") or "seq_call_count_probe_out.txt"
local INPUTS_PATH = os.getenv("SCC_INPUTS")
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

local seq_hits = 0
local function on_seq() seq_hits = seq_hits + 1 end
local ok1, err1 = pcall(function()
    event.onmemoryexecute(on_seq, 0x03001080, "scc_seq")
end)
logln("watch 0x03001080 ok=" .. tostring(ok1) .. " err=" .. tostring(err1))

local done = false
local function on_target()
    if done then return end
    done = true
    local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
    logln(string.format("func_0802401c FIRST: seq_calls_so_far=%d frame=%d cycles=%s",
        seq_hits, emu.framecount(), tostring(ok and cycles or "N/A")))
end
pcall(function()
    event.onmemoryexecute(on_target, 0x0802401c, "scc_target")
end)

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

if not done then
    logln(string.format("Fin sin alcanzar func_0802401c: seq_calls_so_far=%d en %d frames", seq_hits, NUM_FRAMES))
end
out:close()
client.exitCode(0)
