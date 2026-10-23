-- Encuentra en que frame real ocurre la PRIMERA ejecucion del
-- secuenciador de audio (func_03001080) -- ver docs/DECISIONS.md
-- 2026-10-23: nuestro modelo arranca en el frame natural 21; si
-- hardware real arranca mas tarde, confirma que la llamada "de mas"
-- viene de empezar a tickear el secuenciador demasiado temprano.
--
-- Uso: EmuHawk.exe --chromeless --lua=seq_first_call_probe.lua rom.gba

local OUT_PATH = os.getenv("SFC_OUT") or "seq_first_call_probe_out.txt"
local NUM_FRAMES = tonumber(os.getenv("SFC_FRAMES") or "70")
local out = io.open(OUT_PATH, "w")
local function logln(s) out:write(s .. "\n"); out:flush() end

memory.usememorydomain("System Bus")

local hits = 0
local function on_seq()
    hits = hits + 1
    if hits <= 5 then
        local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
        logln(string.format("SEQ call#%d frame=%d cycles=%s", hits, emu.framecount(), tostring(ok and cycles or "N/A")))
    end
end
local ok1, err1 = pcall(function() event.onmemoryexecute(on_seq, 0x03001080, "sfc_seq") end)
logln("watch ok=" .. tostring(ok1) .. " err=" .. tostring(err1))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end
logln(string.format("Fin: %d llamadas totales en %d frames", hits, NUM_FRAMES))
out:close()
client.exitCode(0)
