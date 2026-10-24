local OUT_PATH = os.getenv("GBP_OUT") or "gap_bisect3_out.txt"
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
    {addr=0x0801bafc, name="f_0801bafc"},
    {addr=0x0802c6b0, name="f_0802c6b0"},
    {addr=0x0802ead8, name="f_0802ead8"},
    {addr=0x0803c58c, name="f_0803c58c"},
    {addr=0x0803bfc4, name="f_0803bfc4"},
    {addr=0x0802ce7c, name="f_0802ce7c"},
}
for _, t in ipairs(targets) do
    t.hit = false
    local function on_hit()
        if t.hit then return end
        t.hit = true
        local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
        logln(string.format("%s @0x%08x: frame=%d cycles=%s", t.name, t.addr, emu.framecount(), tostring(ok and cycles or "N/A")))
    end
    pcall(function() event.onmemoryexecute(on_hit, t.addr, "gbp3_" .. t.name) end)
end
for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then joypad.set(inputs[frame])
    else joypad.set({Up=false,Down=false,Left=false,Right=false,A=false,B=false,L=false,R=false,Select=false,Start=false}) end
    emu.frameadvance()
end
logln("Fin")
out:close()
client.exitCode(0)
