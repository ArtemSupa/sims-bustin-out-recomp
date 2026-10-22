-- Script de diagnostico puntual: igual que exec_probe.lua, pero ademas
-- de confirmar que una direccion se ejecuta de verdad, reporta el ciclo
-- real (emu.totalexecutedcycles()) de la PRIMERA vez que se ejecuta --
-- usado para comparar contra g_cpu_cycles en el mismo punto de nuestro
-- modelo (ver docs/DECISIONS.md 2026-10-22, investigacion del contador
-- de slots de guardado en 0x03005d80).
--
-- Uso: EmuHawk.exe --chromeless --lua=exec_cycles_probe.lua rom.gba
-- (EXEC_PROBE_ADDR, EXEC_PROBE_OUT, EXEC_PROBE_FRAMES como en exec_probe.lua)

local ADDR = tonumber(os.getenv("EXEC_PROBE_ADDR") or "0x03001C1C")
local NUM_FRAMES = tonumber(os.getenv("EXEC_PROBE_FRAMES") or "60")
local OUT_PATH = os.getenv("EXEC_PROBE_OUT") or "exec_cycles_probe_out.txt"
local out = io.open(OUT_PATH, "w")
local hit_count = 0

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local function get_cycles()
    local ok, v = pcall(function() return emu.totalexecutedcycles() end)
    if ok then return v end
    return nil
end

local function on_hit()
    hit_count = hit_count + 1
    logln(string.format("HIT #%d: frame=%d cycles=%s", hit_count, emu.framecount(), tostring(get_cycles())))
end

local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, ADDR, "exec_cycles_probe")
end)
logln(string.format("vigilando 0x%08X, onmemoryexecute ok=%s err=%s", ADDR, tostring(ok), tostring(err)))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d hits en 0x%08X en %d frames", hit_count, ADDR, NUM_FRAMES))
out:close()
client.exitCode(0)
