-- Bisecta el swing de ~127000 ciclos entre func_0800109c y
-- func_0800d564 (docs/DECISIONS.md 2026-10-23, bateria de 15
-- checkpoints) -- mide el ciclo real de primera ejecucion de cada
-- funcion conocida en ese rango, una sola corrida.
--
-- Uso: EmuHawk.exe --chromeless --lua=gap_bisect_probe.lua rom.gba
-- (env vars: GBP_OUT, GBP_FRAMES, GBP_INPUT)

local OUT_PATH = os.getenv("GBP_OUT") or "gap_bisect_probe_out.txt"
local NUM_FRAMES = tonumber(os.getenv("GBP_FRAMES") or "30")
local INPUT_CSV = os.getenv("GBP_INPUT")
local out = io.open(OUT_PATH, "w")
local function logln(s) out:write(s .. "\n"); out:flush() end

memory.usememorydomain("System Bus")

local inputs = {}
if INPUT_CSV then
    for line in io.lines(INPUT_CSV) do
        local parts = {}
        for p in line:gmatch("[^,]+") do table.insert(parts, p) end
        if parts[1] ~= "frame" then
            local frame = tonumber(parts[1])
            inputs[frame] = {
                Up=parts[2]=="1", Down=parts[3]=="1", Left=parts[4]=="1", Right=parts[5]=="1",
                A=parts[6]=="1", B=parts[7]=="1", L=parts[8]=="1", R=parts[9]=="1",
                Select=parts[10]=="1", Start=parts[11]=="1",
            }
        end
    end
end

local targets = {
    {addr=0x0800109c, name="f_0800109c"},
    {addr=0x08001108, name="f_08001108"},
    {addr=0x08001128, name="f_08001128"},
    {addr=0x08001168, name="f_08001168"},
    {addr=0x08001188, name="f_08001188"},
    {addr=0x08001304, name="f_08001304"},
    {addr=0x0800132c, name="f_0800132c"},
    {addr=0x08001478, name="f_08001478"},
    {addr=0x080014a4, name="f_080014a4"},
    {addr=0x080015f4, name="f_080015f4"},
    {addr=0x080016f0, name="f_080016f0"},
    {addr=0x0800186c, name="f_0800186c"},
    {addr=0x08001978, name="f_08001978"},
    {addr=0x08001be0, name="f_08001be0"},
    {addr=0x08001c04, name="f_08001c04"},
    {addr=0x08001c78, name="f_08001c78"},
    {addr=0x08001ccc, name="f_08001ccc"},
    {addr=0x08001dcc, name="f_08001dcc"},
    {addr=0x0800201c, name="f_0800201c"},
    {addr=0x080021a0, name="f_080021a0"},
    {addr=0x08002298, name="f_08002298"},
    {addr=0x080023c8, name="f_080023c8"},
    {addr=0x080023e8, name="f_080023e8"},
    {addr=0x08002960, name="f_08002960"},
    {addr=0x08002c30, name="f_08002c30"},
    {addr=0x08002c98, name="f_08002c98"},
    {addr=0x080031e4, name="f_080031e4"},
    {addr=0x08003248, name="f_08003248"},
    {addr=0x080033a4, name="f_080033a4"},
    {addr=0x080034d8, name="f_080034d8"},
    {addr=0x080035c8, name="f_080035c8"},
    {addr=0x08003650, name="f_08003650"},
    {addr=0x080036cc, name="f_080036cc"},
    {addr=0x08003714, name="f_08003714"},
    {addr=0x0800a788, name="f_0800a788"},
    {addr=0x0800a8fc, name="f_0800a8fc"},
    {addr=0x0800a938, name="f_0800a938"},
    {addr=0x0800ad04, name="f_0800ad04"},
    {addr=0x0800af34, name="f_0800af34"},
    {addr=0x0800cd4c, name="f_0800cd4c"},
    {addr=0x0800ce14, name="f_0800ce14"},
    {addr=0x0800cefc, name="f_0800cefc"},
    {addr=0x0800d17c, name="f_0800d17c"},
    {addr=0x0800d3b0, name="f_0800d3b0"},
    {addr=0x0800d4f0, name="f_0800d4f0"},
    {addr=0x0800d564, name="f_0800d564"},
}

for _, t in ipairs(targets) do
    t.hit = false
    local function on_hit()
        if t.hit then return end
        t.hit = true
        local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
        logln(string.format("%s @0x%08x: frame=%d cycles=%s", t.name, t.addr, emu.framecount(), tostring(ok and cycles or "N/A")))
    end
    pcall(function() event.onmemoryexecute(on_hit, t.addr, "gbp_" .. t.name) end)
end

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    else
        joypad.set({Up=false,Down=false,Left=false,Right=false,A=false,B=false,L=false,R=false,Select=false,Start=false})
    end
    emu.frameadvance()
end

logln("Fin")
out:close()
client.exitCode(0)
