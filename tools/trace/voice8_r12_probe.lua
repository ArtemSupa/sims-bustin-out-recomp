-- Script de diagnostico puntual (NO parte del harness de Fase 2 normal):
-- hookea 0x03001c1c (la cola compartida de _user_irq_handler, reusada
-- por el mecanismo real de "voz 8" del mixer Sappy/M4A -- ver
-- docs/DECISIONS.md 2026-10-21 "continuacion", mecanismo completo
-- decodificado) y registra, en el momento EXACTO de esa ejecucion real,
-- el valor real de R12 (heredado del mixer, = channel_struct[+0x14] del
-- canal 0 en EWRAM 0x020008b4) y el contenido real de
-- 0x03004290+R12 (el "destino" que el despacho real leeria ahi).
--
-- IMPORTANTE (ver docs/HARDWARE.md / lecciones de esta sesion): corregir
-- este probe para que corra contra un cartucho SIN .SaveRAM contaminado
-- (mover BizHawk/GBA/SaveRAM/*.SaveRAM* a una carpeta de respaldo antes
-- de correr esto, si existe).
--
-- Uso: EmuHawk.exe --chromeless --lua=voice8_r12_probe.lua rom.gba
-- (env vars: V8_PROBE_OUT, V8_PROBE_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("V8_PROBE_FRAMES") or "900")
local OUT_PATH = os.getenv("V8_PROBE_OUT") or "voice8_r12_probe_out.txt"
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local hit_count = 0
local function on_hit(addr)
    hit_count = hit_count + 1
    local ok_r12, r12 = pcall(function() return emu.getregister("R12") end)
    if not ok_r12 then
        ok_r12, r12 = pcall(function() return emu.getregister("r12") end)
    end
    local chan0_14 = memory.read_s32_le(0x020008b4 + 0x14)
    local target_addr = nil
    local target_val = nil
    if ok_r12 and r12 ~= nil then
        target_addr = 0x03004290 + r12
        local ok_val, v = pcall(function() return memory.read_u32_le(target_addr) end)
        if ok_val then target_val = v end
    end
    logln(string.format(
        "HIT #%d: frame=%d ok_r12=%s R12=%s chan0[+0x14]=%s target_addr=%s target_val=%s",
        hit_count, emu.framecount(), tostring(ok_r12), tostring(r12), tostring(chan0_14),
        target_addr and string.format("0x%x", target_addr) or "nil",
        target_val and string.format("0x%x", target_val) or "nil"))
end
local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, 0x03001c1c, "voice8_r12_probe")
end)
logln("onmemoryexecute(0x03001c1c) ok=" .. tostring(ok) .. " err=" .. tostring(err))

-- Tambien vigilamos directo el campo +0x14 del canal 0 cada frame, para
-- ver su evolucion incluso si el hit de arriba nunca ocurre.
local last_val = nil
for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
    local v = memory.read_s32_le(0x020008b4 + 0x14)
    if v ~= last_val then
        logln(string.format("SAMPLE frame=%d chan0[+0x14]=%d (0x%x)", emu.framecount(), v, v & 0xffffffff))
        last_val = v
    end
end

logln(string.format("Fin: %d hits en 0x03001c1c, en %d frames", hit_count, NUM_FRAMES))
out:close()
client.exitCode(0)
