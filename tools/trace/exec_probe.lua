-- Script de diagnostico puntual: registra si la ejecucion REAL alguna
-- vez visita una direccion dada (con event.onmemoryexecute), para
-- confirmar o descartar que un camino de codigo sea alcanzado de
-- verdad por el juego real durante el arranque.
--
-- Uso: EmuHawk.exe --chromeless --lua=exec_probe.lua rom.gba
-- (variable de entorno EXEC_PROBE_OUT para la ruta de salida,
-- EXEC_PROBE_ADDR para la direccion hex a vigilar, EXEC_PROBE_FRAMES
-- para cuantos frames correr)

local ADDR = tonumber(os.getenv("EXEC_PROBE_ADDR") or "0x03001C1C")
local NUM_FRAMES = tonumber(os.getenv("EXEC_PROBE_FRAMES") or "60")
local OUT_PATH = os.getenv("EXEC_PROBE_OUT") or "exec_probe_out.txt"
local out = io.open(OUT_PATH, "w")
local hit_count = 0

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local function on_hit()
    hit_count = hit_count + 1
    logln("HIT #" .. tostring(hit_count))
    local ok, regs = pcall(emu.getregisters)
    if ok and type(regs) == "table" then
        for k, v in pairs(regs) do
            logln("  " .. tostring(k) .. " = " .. tostring(v))
        end
    else
        logln("  (no se pudieron leer registros: " .. tostring(regs) .. ")")
    end
end

local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, ADDR, "exec_probe")
end)
logln(string.format("vigilando 0x%08X, onmemoryexecute ok=%s err=%s", ADDR, tostring(ok), tostring(err)))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d hits en 0x%08X en %d frames", hit_count, ADDR, NUM_FRAMES))
out:close()
client.exitCode(0)
