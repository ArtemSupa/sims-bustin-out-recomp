-- Bisecta el swing de ~193000 ciclos entre func_0800d564 y
-- func_0800ad04 (los 11 pasos reales de main() entre ambos).
local OUT_PATH = os.getenv("GBP_OUT") or "gap_bisect2_out.txt"
local NUM_FRAMES = tonumber(os.getenv("GBP_FRAMES") or "35")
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
    {addr=0x0800d564, name="f_0800d564"},
    {addr=0x080116b4, name="f_080116b4"},
    {addr=0x08016a48, name="f_08016a48"},
    {addr=0x0801bafc, name="f_0801bafc"},
    {addr=0x0802ce7c, name="f_0802ce7c"},
    {addr=0x08030338, name="f_08030338"},
    {addr=0x08039184, name="f_08039184"},
    {addr=0x08039e78, name="f_08039e78"},
    {addr=0x0802b11c, name="f_0802b11c"},
    {addr=0x0803530c, name="f_0803530c"},
    {addr=0x0801f304, name="f_0801f304"},
    {addr=0x080458b8, name="f_080458b8"},
    {addr=0x0800ad04, name="f_0800ad04"},
}

for _, t in ipairs(targets) do
    t.hit = false
    local function on_hit()
        if t.hit then return end
        t.hit = true
        local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
        logln(string.format("%s @0x%08x: frame=%d cycles=%s", t.name, t.addr, emu.framecount(), tostring(ok and cycles or "N/A")))
    end
    pcall(function() event.onmemoryexecute(on_hit, t.addr, "gbp2_" .. t.name) end)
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
