-- Script de diagnostico puntual: hookea la escritura real de
-- FUN_0801f168 a IWRAM 0x03004250 (ver docs/DECISIONS.md -- el byte
-- que lee func_0802401c como "table[M]" resulto venir de aca, no de un
-- dato de ROM como se creia antes). Registra el valor REAL escrito en
-- hardware real, cada vez, con el frame.
--
-- Corre contra un cartucho SIN .SaveRAM (mover BizHawk/GBA/SaveRAM/*.Sav*
-- antes si existe).
--
-- Uso: EmuHawk.exe --chromeless --lua=table0_write_probe.lua rom.gba
-- (env vars: T0_PROBE_OUT, T0_PROBE_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("T0_PROBE_FRAMES") or "300")
local OUT_PATH = os.getenv("T0_PROBE_OUT") or "table0_write_probe_out.txt"
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local write_hits = 0
local function on_write(addr, val)
    write_hits = write_hits + 1
    logln(string.format("WRITE #%d: frame=%d addr=0x%x val=%d (0x%x)", write_hits, emu.framecount(), addr, val, val))
end
local ok, err = pcall(function()
    event.onmemorywrite(on_write, 0x03004250, "table0_write_probe")
end)
logln("onmemorywrite(0x3004250) ok=" .. tostring(ok) .. " err=" .. tostring(err))

local f168_hits = 0
local function on_f168(addr)
    f168_hits = f168_hits + 1
    if f168_hits <= 5 then
        logln(string.format("0801f168 HIT #%d: frame=%d", f168_hits, emu.framecount()))
    end
end
local ok2, err2 = pcall(function()
    event.onmemoryexecute(on_f168, 0x0801f168, "table0_f168")
end)
logln("onmemoryexecute(0x0801f168) ok=" .. tostring(ok2) .. " err=" .. tostring(err2))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d writes a 0x3004250, %d hits en 0x0801f168, en %d frames",
    write_hits, f168_hits, NUM_FRAMES))
out:close()
client.exitCode(0)
