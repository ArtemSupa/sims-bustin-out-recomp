-- Script de diagnostico puntual (NO parte del harness de Fase 2 normal):
-- corre la ROM real en BizHawk (core mGBA) y registra, via
-- event.onmemoryexecute, cada vez que la ejecucion real llega a
-- 0x08027e20 (func_08027e20, la funcion real que compara
-- *0x03004350 contra *0x03004390 -- ver docs/DECISIONS.md 2026-10-21,
-- investigacion del dead-end "voz 8") -- imprime los valores REALES
-- de esas dos direcciones de IWRAM en ese momento exacto, mas el
-- frame real y el valor de retorno real de la funcion (para saber si
-- el "gate" se cumple o no en hardware real).
--
-- Uso: EmuHawk.exe --chromeless --lua=gate_probe.lua rom.gba
-- (variables de entorno GATE_PROBE_OUT para la ruta de salida,
-- GATE_PROBE_FRAMES para cuantos frames correr)

local NUM_FRAMES = tonumber(os.getenv("GATE_PROBE_FRAMES") or "600")
local OUT_PATH = os.getenv("GATE_PROBE_OUT") or "gate_probe_out.txt"
local out = io.open(OUT_PATH, "w")
local hit_count = 0

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local function on_hit_gate(addr)
    hit_count = hit_count + 1
    local valA = memory.read_u32_le(0x03004350)
    local valB = memory.read_u32_le(0x03004390)
    logln(string.format(
        "GATE HIT #%d: frame=%d valA(0x4350)=%d(0x%x) valB(0x4390)=%d(0x%x) DIFFERENT=%s",
        hit_count, emu.framecount(), valA, valA, valB, valB, tostring(valA ~= valB)))
end

local ok, err = pcall(function()
    event.onmemoryexecute(on_hit_gate, 0x08027e20, "gate_probe")
end)
logln("onmemoryexecute(0x08027e20) ok=" .. tostring(ok) .. " err=" .. tostring(err))

-- Tambien vigilamos si func_08027cac (0x08027cac) y func_0802401c
-- (0x0802401c) llegan a ejecutarse, para saber en que orden/frame pasa
-- cada cosa en hardware real.
local cac_hits = 0
local function on_hit_cac(addr)
    cac_hits = cac_hits + 1
    logln(string.format("CAC HIT #%d: frame=%d (func_08027cac)", cac_hits, emu.framecount()))
end
local ok2, err2 = pcall(function()
    event.onmemoryexecute(on_hit_cac, 0x08027cac, "gate_probe_cac")
end)
logln("onmemoryexecute(0x08027cac) ok=" .. tostring(ok2) .. " err=" .. tostring(err2))

local snd_hits = 0
local function on_hit_snd(addr)
    snd_hits = snd_hits + 1
    logln(string.format("SND HIT #%d: frame=%d (func_0802401c)", snd_hits, emu.framecount()))
end
local ok3, err3 = pcall(function()
    event.onmemoryexecute(on_hit_snd, 0x0802401c, "gate_probe_snd")
end)
logln("onmemoryexecute(0x0802401c) ok=" .. tostring(ok3) .. " err=" .. tostring(err3))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d hits en 0x08027e20, %d hits en 0x08027cac, %d hits en 0x0802401c, en %d frames",
    hit_count, cac_hits, snd_hits, NUM_FRAMES))
out:close()
client.exitCode(0)
