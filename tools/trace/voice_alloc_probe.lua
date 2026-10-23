-- Rastrea cada ejecucion real de FUN_03000094 (el asignador de voces) y,
-- justo antes, el contador de secuencia real en IWRAM 0x03000600 (leido
-- via el puntero en 0x30002dc) -- ver docs/DECISIONS.md 2026-10-22,
-- "arnes determinista": en nuestro modelo, la PRIMERA llamada ve el
-- contador en 0 (-> 1 tras incrementar), y el AND contra el byte de
-- tabla ROM-constante (0x03000092, vale 0x02) da 0, lo que dispara el
-- hardcodeo de voz=8. Esto compara si hardware real ve lo mismo en su
-- primera llamada, o si el contador ya viene mas alto (indicio de
-- llamadas anteriores que a nosotros nos faltan).
--
-- Uso: EmuHawk.exe --chromeless --lua=voice_alloc_probe.lua rom.gba
-- (env vars: VAP_OUT, VAP_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("VAP_FRAMES") or "900")
local OUT_PATH = os.getenv("VAP_OUT") or "voice_alloc_probe_out.txt"
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local hit = 0
local function on_hit()
    hit = hit + 1
    local counter_ptr = memory.read_u32_le(0x030002dc)
    local counter_val = memory.read_u32_le(counter_ptr)
    local table_ptr = memory.read_u32_le(0x030002e0)
    local table_b0 = memory.read_u8(table_ptr)
    logln(string.format("CALL #%d frame=%d counter_ptr=0x%08x counter_val=0x%x table_ptr=0x%08x table[0]=0x%02x",
        hit, emu.framecount(), counter_ptr, counter_val, table_ptr, table_b0))
end
local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, 0x03000094, "vap_03000094")
end)
logln("watch 0x03000094 ok=" .. tostring(ok) .. " err=" .. tostring(err))

-- Control: func_0802401c ya esta confirmado que SI corre en hardware
-- real (427 veces en 900 frames, sesiones anteriores) -- si este
-- contador da 0 tambien, el problema es del probe, no un hallazgo real.
local hit_401c = 0
local function on_hit_401c() hit_401c = hit_401c + 1 end
pcall(function()
    event.onmemoryexecute(on_hit_401c, 0x0802401c, "vap_0802401c")
end)

-- Cadena real (backtrace de gdb en nuestro modelo, ver docs/DECISIONS.md
-- 2026-10-22): func_0802401c -> func_08040ffc -> func_0804c878 (via
-- dispatch indirecto) -> func_030002ec (via dispatch indirecto) ->
-- func_03000094. Se vigilan los 3 eslabones intermedios para encontrar
-- en CUAL nivel diverge hardware real (deja de seguir la misma cadena).
local hit_40ffc, hit_4c878, hit_2ec = 0, 0, 0
pcall(function() event.onmemoryexecute(function() hit_40ffc = hit_40ffc + 1 end, 0x08040ffc, "vap_08040ffc") end)
pcall(function() event.onmemoryexecute(function() hit_4c878 = hit_4c878 + 1 end, 0x0804c878, "vap_0804c878") end)
pcall(function() event.onmemoryexecute(function() hit_2ec = hit_2ec + 1 end, 0x030002ec, "vap_030002ec") end)

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: 0x03000094=%d 0x08040ffc=%d 0x0804c878=%d 0x030002ec=%d 0x0802401c(control)=%d, en %d frames",
    hit, hit_40ffc, hit_4c878, hit_2ec, hit_401c, NUM_FRAMES))
out:close()
client.exitCode(0)
