-- Script de diagnostico puntual (NO parte del harness de Fase 2 normal):
-- corre la ROM real en BizHawk (core mGBA) y registra, via callbacks
-- reales de memoria del emulador (event.onmemorywrite/onmemoryexecute):
--   1) cualquier escritura a REG_IE (0x04000200) -- para saber si el
--      juego real la habilita en algun momento, y con que valor.
--   2) cada vez que la ejecucion real llega a 0x0801f970 (FUN_0801f970,
--      la rutina de "esperar VBlank" via polling de IWRAM, ver
--      docs/DECISIONS.md 2026-10-21) -- imprime el valor REAL de
--      IE/IF/IME/DISPSTAT en ese momento exacto.
--
-- Uso: EmuHawk.exe --chromeless --lua=ie_probe.lua rom.gba
-- (variable de entorno IE_PROBE_OUT para la ruta de salida)

local NUM_FRAMES = 23
local OUT_PATH = os.getenv("IE_PROBE_OUT") or "ie_probe_out.txt"
local out = io.open(OUT_PATH, "w")
local ie_write_count = 0
local hit_count = 0

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

memory.usememorydomain("System Bus")

local function on_ie_write(addr, value)
    ie_write_count = ie_write_count + 1
    local regs = emu.getregisters()
    local pc = regs["R15"] or regs["PC"] or -1
    logln(string.format("IE WRITE #%d: frame=%d addr=0x%08X valor=0x%04X PC=0x%08X",
        ie_write_count, emu.framecount(), addr, value or -1, pc))
end

local function on_hit_0801f970(addr)
    hit_count = hit_count + 1
    local ie = memory.read_u16_le(0x04000200)
    local ifr = memory.read_u16_le(0x04000202)
    local ime = memory.read_u16_le(0x04000208)
    local dispstat = memory.read_u16_le(0x04000004)
    logln(string.format(
        "HIT 0x%08X #%d: frame=%d IE=0x%04X IF=0x%04X IME=0x%04X DISPSTAT=0x%04X",
        addr, hit_count, emu.framecount(), ie, ifr, ime, dispstat))
end

local ok1, err1 = pcall(function()
    event.onmemorywrite(on_ie_write, 0x04000200, "ie_probe_write")
end)
logln("onmemorywrite ok=" .. tostring(ok1) .. " err=" .. tostring(err1))

local ok2, err2 = pcall(function()
    event.onmemoryexecute(on_hit_0801f970, 0x0801f970, "ie_probe_exec")
end)
logln("onmemoryexecute ok=" .. tostring(ok2) .. " err=" .. tostring(err2))

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d escrituras a IE, %d hits en 0x0801f970", ie_write_count, hit_count))
out:close()
client.exitCode(0)
