-- Verifica el costo real por llamada de func_0804c9bc (escaneo de
-- EEPROM, ver docs/DECISIONS.md 2026-10-24) contra hardware real --
-- loguea TODAS las ejecuciones (no solo la primera) con ciclo real,
-- para comparar directo contra nuestro modelo sin pasar por una
-- resta derivada que podria esconder un error de medicion.
local OUT_PATH = os.getenv("GBP_OUT") or "verify_c9bc_out.txt"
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
local count = 0
local function on_hit()
    count = count + 1
    local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
    if count <= 10 or count % 100 == 0 then
        logln(string.format("call#%d frame=%d cycles=%s", count, emu.framecount(), tostring(ok and cycles or "N/A")))
    end
end
pcall(function() event.onmemoryexecute(on_hit, 0x0804c9bc, "verify_c9bc") end)
for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then joypad.set(inputs[frame])
    else joypad.set({Up=false,Down=false,Left=false,Right=false,A=false,B=false,L=false,R=false,Select=false,Start=false}) end
    emu.frameadvance()
end
logln(string.format("Fin total_calls=%d", count))
out:close()
client.exitCode(0)
