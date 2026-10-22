-- Script de diagnostico puntual: encuentra el momento real (frame y
-- ciclos de CPU) en que se escribe EWRAM 0x02002810 con un valor
-- distinto de cero -- primera divergencia real encontrada comparando
-- el frame 1 contra la traza golden de Fase 2 (ver docs/DECISIONS.md
-- 2026-10-22).
--
-- Corre contra un cartucho SIN .SaveRAM (mover BizHawk/GBA/SaveRAM/*.Sav*
-- antes si existe).
--
-- Uso: EmuHawk.exe --chromeless --lua=ewram_f1_probe.lua rom.gba
-- (env vars: EF1_PROBE_OUT, EF1_PROBE_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("EF1_PROBE_FRAMES") or "10")
local OUT_PATH = os.getenv("EF1_PROBE_OUT") or "ewram_f1_probe_out.txt"
local out = io.open(OUT_PATH, "w")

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

local write_hits = 0
local function on_write(addr, val)
    write_hits = write_hits + 1
    logln(string.format("WRITE #%d: frame=%d addr=0x%x val=0x%x cycles=%s",
        write_hits, emu.framecount(), addr, val, tostring(get_cycles())))
end
local ok, err = pcall(function()
    event.onmemorywrite(on_write, 0x02002810, "ewram_f1_probe")
end)
logln("onmemorywrite(0x02002810) ok=" .. tostring(ok) .. " err=" .. tostring(err))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d writes a 0x02002810, en %d frames", write_hits, NUM_FRAMES))
out:close()
client.exitCode(0)
