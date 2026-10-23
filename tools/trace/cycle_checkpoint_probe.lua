-- Re-mide la brecha de calibracion de ciclos de CPU contra hardware
-- real, desde cero (ver docs/DECISIONS.md 2026-10-23: la pista vieja,
-- func_0804ca80, quedo descartada -- las correcciones de calibracion
-- de sesiones posteriores pueden haber movido el numero sin que nadie
-- lo re-midiera). Reusa el mismo checkpoint ya establecido
-- (0x02002810, la escritura del free-list real de func_08027b88) para
-- poder comparar directo contra la ultima medicion conocida (~5.5%,
-- 2026-10-22).
--
-- Uso: EmuHawk.exe --chromeless --lua=cycle_checkpoint_probe.lua rom.gba
-- (env vars: CCP_ADDR, CCP_FRAMES, CCP_OUT)

local ADDR = tonumber(os.getenv("CCP_ADDR") or "0x02002810")
local NUM_FRAMES = tonumber(os.getenv("CCP_FRAMES") or "120")
local OUT_PATH = os.getenv("CCP_OUT") or "cycle_checkpoint_probe_out.txt"
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local hit_count = 0
local function on_hit(addr, val)
    hit_count = hit_count + 1
    local ok, cycles = pcall(function() return emu.totalexecutedcycles() end)
    logln(string.format("WRITE #%d addr=0x%08x val=0x%x frame=%d cycles=%s",
        hit_count, addr, val, emu.framecount(), tostring(ok and cycles or "N/A")))
end

local ok, err = pcall(function()
    event.onmemorywrite(on_hit, ADDR, "ccp_write")
end)
logln(string.format("vigilando escritura a 0x%08X, onmemorywrite ok=%s err=%s", ADDR, tostring(ok), tostring(err)))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d escrituras en %d frames", hit_count, NUM_FRAMES))
out:close()
client.exitCode(0)
