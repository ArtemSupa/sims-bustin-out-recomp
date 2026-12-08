-- Sonda de DMA de sonido: averigua COMO maneja el juego, en hardware
-- real, el streaming de audio por DMA1/DMA2 hacia los FIFO.
--
-- Motivo (2026-12-08): con el audio ya conectado a SDL, lo que se oye no
-- es el juego sino pitidos y silencios. Medido en nuestro runtime: la
-- direccion de origen del DMA de sonido NUNCA vuelve al principio del
-- buffer de mezcla -- trepa linealmente por la EWRAM y a los 1104 bytes
-- (0x450, el largo exacto del buffer del canal A) se sale a leer lo que
-- haya mas alla. Y en 1600 frames vemos UNA sola habilitacion de
-- DMA1/DMA2 y despues un apagado de DMA1 que nunca se revierte.
--
-- En hardware real el origen solo puede "rebobinar" de una forma: que el
-- juego vuelva a habilitar el canal (el controlador copia SAD a un
-- registro interno justo en ese momento, GBATEK). Asi que la pregunta
-- que esta sonda contesta es puntual:
--
--   1. Cuantas veces por frame escribe el juego DMA1CNT_H / DMA2CNT_H?
--      Si es una vez por frame, nuestro runtime se esta perdiendo esas
--      escrituras. Si de verdad es una sola vez en todo el arranque,
--      entonces el rebobinado pasa por otro lado y hay que buscarlo.
--   2. Que valores tienen SAD/CNT en cada reinicio -- el largo real del
--      buffer y si los dos canales apuntan a mitades distintas.
--   3. Cuanto del buffer de mezcla tiene datos de verdad. Si en hardware
--      real tambien esta casi todo en cero, el problema no es el DMA
--      sino el mezclador por software del motor de sonido.
--
-- Uso: EmuHawk.exe --chromeless --lua=sound_dma_probe.lua rom.gba
--   SDP_FRAMES   cantidad de frames a correr (default 600)
--   SDP_OUT      archivo de log (default sound_dma_probe_out.txt)
--   SDP_INPUTS   CSV de secuencia de input (opcional)
--   SDP_BUF      direccion base del buffer de mezcla (default 0x02000000)
--   SDP_BUFLEN   largo de CADA mitad del buffer en bytes (default 0x450)

local NUM_FRAMES = tonumber(os.getenv("SDP_FRAMES") or "600")
local OUT_PATH = os.getenv("SDP_OUT") or "sound_dma_probe_out.txt"
local INPUTS_PATH = os.getenv("SDP_INPUTS")
local BUF_BASE = tonumber(os.getenv("SDP_BUF") or "0x02000000")
local BUF_LEN = tonumber(os.getenv("SDP_BUFLEN") or "0x450")

local out = io.open(OUT_PATH, "w")
local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

-- Registros vigilados. Los SAD/DAD/CNT_L de DMA son WRITE-ONLY en
-- hardware real (GBATEK), asi que solo el hook de escritura dice la
-- verdad sobre ellos; CNT_H si se puede leer.
local REGS = {
    { name = "SOUNDCNT_H", addr = 0x04000082, w = 16, ro = true  },
    { name = "SOUNDCNT_X", addr = 0x04000084, w = 16, ro = true  },
    { name = "SOUNDBIAS",  addr = 0x04000088, w = 16, ro = true  },
    { name = "DMA1SAD",    addr = 0x040000BC, w = 32, ro = false },
    { name = "DMA1DAD",    addr = 0x040000C0, w = 32, ro = false },
    { name = "DMA1CNT_L",  addr = 0x040000C4, w = 16, ro = false },
    { name = "DMA1CNT_H",  addr = 0x040000C6, w = 16, ro = true  },
    { name = "DMA2SAD",    addr = 0x040000C8, w = 32, ro = false },
    { name = "DMA2DAD",    addr = 0x040000CC, w = 32, ro = false },
    { name = "DMA2CNT_L",  addr = 0x040000D0, w = 16, ro = false },
    { name = "DMA2CNT_H",  addr = 0x040000D2, w = 16, ro = true  },
    { name = "TM0CNT_L",   addr = 0x04000100, w = 16, ro = false },
    { name = "TM0CNT_H",   addr = 0x04000102, w = 16, ro = true  },
    { name = "TM1CNT_L",   addr = 0x04000104, w = 16, ro = false },
    { name = "TM1CNT_H",   addr = 0x04000106, w = 16, ro = true  },
}

local BUTTON_NAMES = { "Up", "Down", "Left", "Right", "A", "B", "L", "R", "Select", "Start" }

local function read_inputs(path)
    local inputs = {}
    if not path or path == "" then return inputs end
    local f = io.open(path, "r")
    if not f then error("No se pudo abrir inputs: " .. path) end
    f:read("*l")
    for line in f:lines() do
        local fields = {}
        for field in line:gmatch("[^,]+") do fields[#fields + 1] = field end
        local frame = tonumber(fields[1])
        if frame then
            local buttons = {}
            for i, name in ipairs(BUTTON_NAMES) do
                buttons[name] = fields[i + 1] == "1"
            end
            inputs[frame] = buttons
        end
    end
    f:close()
    return inputs
end

local inputs = read_inputs(INPUTS_PATH)

memory.usememorydomain("System Bus")

local writes = {}
local hooks_ok = 0
local hooks_failed = {}

local function make_cb(name)
    return function(addr, val, flags)
        local vcount = memory.read_u16_le(0x04000006) or 0
        local e = writes[name]
        if not e then
            writes[name] = { n = 1, vmin = vcount, vmax = vcount, first = val, last = val }
        else
            e.n = e.n + 1
            if vcount < e.vmin then e.vmin = vcount end
            if vcount > e.vmax then e.vmax = vcount end
            e.last = val
        end
    end
end

for _, r in ipairs(REGS) do
    local ok = pcall(function()
        event.onmemorywrite(make_cb(r.name), r.addr, "System Bus")
    end)
    if ok then
        hooks_ok = hooks_ok + 1
    else
        hooks_failed[#hooks_failed + 1] = r.name
    end
end

logln(string.format("# hooks de escritura instalados: %d/%d", hooks_ok, #REGS))
if #hooks_failed > 0 then
    logln("# hooks FALLIDOS: " .. table.concat(hooks_failed, ","))
end
logln(string.format("# frames=%d inputs=%s buffer=%08x len=%x (x2 mitades)",
    NUM_FRAMES, tostring(INPUTS_PATH), BUF_BASE, BUF_LEN))
logln("# SNAP = registros legibles al final del frame (solo si cambio)")
logln("# WR   = escrituras durante el frame: REG=ultimo valor xN @lineas")
logln("# BUF  = del buffer de mezcla: cuantos bytes != 0 de cada mitad, y min..max")
logln("")

local function snapshot()
    local parts = {}
    for _, r in ipairs(REGS) do
        if r.ro then
            parts[#parts + 1] = string.format("%s=%04x", r.name, memory.read_u16_le(r.addr) or 0)
        end
    end
    return table.concat(parts, " ")
end

local function format_writes()
    local parts = {}
    for _, r in ipairs(REGS) do
        local e = writes[r.name]
        if e then
            local fmt = (r.w == 32) and "%s=%08x" or "%s=%04x"
            local head = string.format(fmt, r.name, e.last)
            if e.vmin == e.vmax then
                parts[#parts + 1] = string.format("%s x%d @L%d", head, e.n, e.vmin)
            else
                parts[#parts + 1] = string.format("%s x%d @L%d..%d", head, e.n, e.vmin, e.vmax)
            end
        end
    end
    return parts
end

-- Resumen del contenido de cada mitad del buffer de mezcla. Lo que
-- importa no es el valor exacto sino si hay se\241al: bytes distintos de
-- cero, y el rango. En hardware real el FIFO es de 8 bits CON signo, asi
-- que silencio = 0x00 y una onda de verdad usa todo el rango.
local function buf_summary(base)
    local nz, vmin, vmax = 0, 255, 0
    for i = 0, BUF_LEN - 1 do
        local b = memory.read_u8(base + i) or 0
        if b ~= 0 then nz = nz + 1 end
        if b < vmin then vmin = b end
        if b > vmax then vmax = b end
    end
    return string.format("nz=%d/%d rango=%02x..%02x", nz, BUF_LEN, vmin, vmax)
end

local last_snap = nil
for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end

    writes = {}
    emu.frameadvance()

    local snap = snapshot()
    local wr = format_writes()

    if snap ~= last_snap then
        logln(string.format("frame=%-4d SNAP %s", frame, snap))
        last_snap = snap
    end
    if #wr > 0 then
        logln(string.format("frame=%-4d WR   %s", frame, table.concat(wr, " | ")))
    end
    if (frame % 30) == 0 then
        logln(string.format("frame=%-4d BUF  A: %s | B: %s",
            frame, buf_summary(BUF_BASE), buf_summary(BUF_BASE + BUF_LEN)))
    end
end

logln("")
logln("# fin")
out:close()
client.exit()
