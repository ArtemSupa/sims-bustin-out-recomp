-- Script de diagnostico puntual: encuentra el momento real (frame y,
-- si la API lo expone, ciclos de CPU totales) en que se copia
-- _user_irq_handler a IWRAM 0x03001ba0 -- usado para calibrar el
-- modelo de ciclos de CPU contra este punto exacto (ver
-- docs/DECISIONS.md 2026-10-22, segunda divergencia real encontrada
-- comparando contra la traza golden de Fase 2).
--
-- Corre contra un cartucho SIN .SaveRAM (mover BizHawk/GBA/SaveRAM/*.Sav*
-- antes si existe).
--
-- Uso: EmuHawk.exe --chromeless --lua=irq_handler_copy_probe.lua rom.gba
-- (env vars: IRQCOPY_PROBE_OUT, IRQCOPY_PROBE_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("IRQCOPY_PROBE_FRAMES") or "40")
local OUT_PATH = os.getenv("IRQCOPY_PROBE_OUT") or "irq_handler_copy_probe_out.txt"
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
    event.onmemorywrite(on_write, 0x03001ba0, "irq_handler_copy_probe")
end)
logln("onmemorywrite(0x3001ba0) ok=" .. tostring(ok) .. " err=" .. tostring(err))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
    local b0 = memory.read_u8(0x03001ba0)
    if frame <= 3 or b0 ~= 0 then
        logln(string.format("SAMPLE frame=%d byte[0x3001ba0]=0x%x cycles=%s",
            frame, b0, tostring(get_cycles())))
    end
end

logln(string.format("Fin: %d writes a 0x3001ba0, en %d frames", write_hits, NUM_FRAMES))
out:close()
client.exitCode(0)
