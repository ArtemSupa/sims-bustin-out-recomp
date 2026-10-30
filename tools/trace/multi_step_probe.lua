-- Mide el ciclo Y FRAME real de ejecucion de varias direcciones a la
-- vez (los pasos de inicializacion de main() ya identificados en
-- docs/DECISIONS.md 2026-10-23, biseccion del tramo "arranque ->
-- IME=1") -- una sola corrida de BizHawk en vez de una por direccion.
--
-- EXTENDIDO 2026-10-30 (docs/DECISIONS.md, "medir donde se acumula
-- el desfasaje de 2 frames"): soporta input real (mismo patron que
-- event_selector_probe.lua/mixer_retire_probe.lua) para poder correr
-- el MISMO `a_at_60.csv` sintetico que reveló el desfasaje de 2
-- frames contra el modelo, y agrega el propio punto de "voz 8"
-- (0x03000ddc, filtrado al canal 0x020008b4 real) como checkpoint
-- final de la cadena.
--
-- Uso: EmuHawk.exe --chromeless --lua=multi_step_probe.lua rom.gba
-- (env vars: MSP_OUT, MSP_FRAMES, MSP_INPUTS)

local OUT_PATH = os.getenv("MSP_OUT") or "multi_step_probe_out.txt"
local NUM_FRAMES = tonumber(os.getenv("MSP_FRAMES") or "35")
local INPUTS_PATH = os.getenv("MSP_INPUTS")
local out = io.open(OUT_PATH, "w")
local function logln(s) out:write(s .. "\n"); out:flush() end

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

local targets = {
    {addr=0x08025c0c, name="main_entry"},
    {addr=0x080393d4, name="step_080393d4"},
    {addr=0x080350a4, name="step_080350a4"},
    {addr=0x0801f854, name="step_0801f854"},
    {addr=0x08027830, name="step_08027830"},
    {addr=0x0801adf8, name="step_0801adf8"},
    {addr=0x08044fa0, name="step_08044fa0"},
    {addr=0x08037c0c, name="step_08037c0c_savescan"},
    {addr=0x08027d54, name="step_08027d54"},
    {addr=0x08047724, name="step_08047724"},
    {addr=0x0800109c, name="step_0800109c"},
    {addr=0x0800d564, name="step_0800d564"},
    {addr=0x080116b4, name="step_080116b4"},
    {addr=0x08016a48, name="step_08016a48"},
    {addr=0x0801f8a8, name="step_IME_enable"},
}

for _, t in ipairs(targets) do
    t.hit = false
    local function on_hit()
        if t.hit then return end
        t.hit = true
        local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
        logln(string.format("%s @0x%08x: frame=%d cycles=%s", t.name, t.addr, emu.framecount(), tostring(ok and cycles or "N/A")))
    end
    pcall(function() event.onmemoryexecute(on_hit, t.addr, "msp_" .. t.name) end)
end

-- Checkpoint final: el sitio real de "voz 8" (mov lr,pc; bx r6),
-- filtrado al canal que crashea en nuestro modelo (0x020008b4) --
-- primera vez que este canal especifico pasa por ahi en esta corrida.
local voice8_hit = false
local function on_voice8()
    if voice8_hit then return end
    local ok, r7 = pcall(function() return emu.getregister("R7") end)
    if not ok or r7 ~= 0x020008b4 then return end
    voice8_hit = true
    local okc, cycles = pcall(function() return emu.totalexecutedcycles() end)
    logln(string.format("voice8_chan0 @0x03000ddc: frame=%d cycles=%s", emu.framecount(), tostring(okc and cycles or "N/A")))
end
pcall(function() event.onmemoryexecute(on_voice8, 0x03000ddc, "msp_voice8") end)

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

logln("Fin")
out:close()
client.exitCode(0)
