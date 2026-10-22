-- Script de diagnostico puntual (NO parte del harness de Fase 2 normal):
-- corre la ROM real en BizHawk (core mGBA) y registra, via
-- event.onmemoryexecute, cada vez que la ejecucion real llega a
-- 0x0802401c (func_0802401c -- ver docs/DECISIONS.md 2026-10-21,
-- investigacion del dead-end "voz 8", ahora rastreada hasta esta
-- funcion) -- imprime el valor REAL del byte de modo en IWRAM
-- 0x03004111 ([0x030040e0+0x31]) y el halfword de la tabla de bits
-- en 0x03004250 indexado por ese byte (tabla real: base+M*2), para
-- saber que camino de la funcion toma hardware real.
--
-- Tambien registra cada escritura detectable al byte 0x03004111
-- (si la API de BizHawk lo permite) para encontrar quien lo escribe
-- y con que valor, en hardware real.
--
-- Uso: EmuHawk.exe --chromeless --lua=mode_byte_probe.lua rom.gba
-- (env vars: MODE_PROBE_OUT, MODE_PROBE_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("MODE_PROBE_FRAMES") or "600")
local OUT_PATH = os.getenv("MODE_PROBE_OUT") or "mode_byte_probe_out.txt"
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local hit_count = 0
local last_m = nil
local function on_hit_0802401c(addr)
    hit_count = hit_count + 1
    local m = memory.read_u8(0x03004111)
    local bits = memory.read_u16_le(0x03004250 + m * 2)
    local changed = (m ~= last_m)
    logln(string.format(
        "0802401c HIT #%d: frame=%d M(0x3004111)=%d bits(table[M])=0x%x bit0=%d changed=%s",
        hit_count, emu.framecount(), m, bits, bits & 1, tostring(changed)))
    last_m = m
end
local ok, err = pcall(function()
    event.onmemoryexecute(on_hit_0802401c, 0x0802401c, "mode_byte_probe_exec")
end)
logln("onmemoryexecute(0x0802401c) ok=" .. tostring(ok) .. " err=" .. tostring(err))

-- Intento opcional: hook de escritura directa sobre el byte de modo,
-- si esta version de BizHawk/mGBA expone memory.registerwrite o
-- event.onmemorywrite. Si no existe, el pcall falla silenciosamente
-- y seguimos solo con el muestreo por ejecucion de arriba.
local write_hits = 0
local function on_write(addr, val)
    write_hits = write_hits + 1
    logln(string.format("WRITE #%d: frame=%d addr=0x%x val=0x%x", write_hits, emu.framecount(), addr, val))
end
local ok2, err2 = pcall(function()
    event.onmemorywrite(on_write, 0x03004111, "mode_byte_probe_write")
end)
logln("onmemorywrite(0x3004111) ok=" .. tostring(ok2) .. " err=" .. tostring(err2))

-- Muestreo incondicional por frame (no depende de que la funcion se
-- ejecute): asi vemos la EVOLUCION del byte de modo entera, incluso
-- si 0x0802401c nunca se ejecuta en real hardware durante la ventana
-- de prueba.
for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
    local m = memory.read_u8(0x03004111)
    if m ~= last_m then
        logln(string.format("SAMPLE frame=%d M(0x3004111) changed to %d", emu.framecount(), m))
        last_m = m
    end
end

logln(string.format("Fin: %d hits en 0x0802401c, %d writes detectadas en 0x3004111, en %d frames",
    hit_count, write_hits, NUM_FRAMES))
out:close()
client.exitCode(0)
