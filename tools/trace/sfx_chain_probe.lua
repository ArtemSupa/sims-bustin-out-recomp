-- Script de diagnostico puntual (NO parte del harness de Fase 2 normal):
-- sigue la cadena real de disparo de sonido que, en nuestra simulacion,
-- termina en el mecanismo de "voz 8" (ver docs/DECISIONS.md). Hookea:
--   - 0x0802401c (func_0802401c): registra cuantas veces se ejecuta.
--   - 0x08040ffc (func_08040ffc, "reproducir efecto de sonido por ID"):
--     registra R0 real (el ID de sonido) en cada llamada real.
--   - 0x03000094 (FUN_03000094, el alocador real de canales Sappy/M4A):
--     registra R3 real (determina la "voz") en cada llamada real.
--   - 0x030009b0 (FUN_030009b0, el handler de voz 8 especifico): cuenta
--     cuantas veces se activa realmente la voz 8.
--
-- Corre contra un cartucho SIN .SaveRAM (mover BizHawk/GBA/SaveRAM/*.Sav*
-- antes si existe -- ver leccion de esta sesion).
--
-- Uso: EmuHawk.exe --chromeless --lua=sfx_chain_probe.lua rom.gba
-- (env vars: SFX_PROBE_OUT, SFX_PROBE_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("SFX_PROBE_FRAMES") or "300")
local OUT_PATH = os.getenv("SFX_PROBE_OUT") or "sfx_chain_probe_out.txt"
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local function get_reg(name)
    local ok, v = pcall(function() return emu.getregister(name) end)
    if ok then return v end
    local ok2, v2 = pcall(function() return emu.getregister(string.lower(name)) end)
    if ok2 then return v2 end
    return nil
end

local n_401c, n_40ffc, n_94, n_9b0 = 0, 0, 0, 0

event.onmemoryexecute(function()
    n_401c = n_401c + 1
end, 0x0802401c, "sfx_401c")

event.onmemoryexecute(function()
    n_40ffc = n_40ffc + 1
    local r0 = get_reg("R0")
    logln(string.format("08040ffc HIT #%d: frame=%d R0(sfx_id)=%s", n_40ffc, emu.framecount(), tostring(r0)))
end, 0x08040ffc, "sfx_40ffc")

event.onmemoryexecute(function()
    n_94 = n_94 + 1
    local r3 = get_reg("R3")
    local r0 = get_reg("R0")
    local r1 = get_reg("R1")
    local r2 = get_reg("R2")
    logln(string.format("03000094 HIT #%d: frame=%d R0=%s R1=%s R2=%s R3=%s",
        n_94, emu.framecount(), tostring(r0), tostring(r1), tostring(r2), tostring(r3)))
end, 0x03000094, "sfx_94")

event.onmemoryexecute(function()
    n_9b0 = n_9b0 + 1
    logln(string.format("030009b0 (voz 8) HIT #%d: frame=%d", n_9b0, emu.framecount()))
end, 0x030009b0, "sfx_9b0")

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: 0802401c=%d 08040ffc=%d 03000094=%d 030009b0(voz8)=%d, en %d frames",
    n_401c, n_40ffc, n_94, n_9b0, NUM_FRAMES))
out:close()
client.exitCode(0)
