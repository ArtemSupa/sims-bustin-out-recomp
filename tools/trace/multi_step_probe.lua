-- Mide el ciclo real de ejecucion de varias direcciones a la vez (los
-- pasos de inicializacion de main() ya identificados en
-- docs/DECISIONS.md 2026-10-23, biseccion del tramo "arranque ->
-- IME=1") -- una sola corrida de BizHawk en vez de una por direccion.
--
-- Uso: EmuHawk.exe --chromeless --lua=multi_step_probe.lua rom.gba
-- (env vars: MSP_OUT, MSP_FRAMES)

local OUT_PATH = os.getenv("MSP_OUT") or "multi_step_probe_out.txt"
local NUM_FRAMES = tonumber(os.getenv("MSP_FRAMES") or "35")
local out = io.open(OUT_PATH, "w")
local function logln(s) out:write(s .. "\n"); out:flush() end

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

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln("Fin")
out:close()
client.exitCode(0)
