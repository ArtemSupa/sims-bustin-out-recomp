-- Sonda de features de PPU: averigua QUE features del PPU usa realmente
-- el juego en hardware real, frame por frame, y en que scanline las
-- escribe.
--
-- Motivo (ver docs/DECISIONS.md 2026-11-23): el compositor de este
-- recomp (`src/runtime/compositor.c`) renderiza el frame ENTERO en una
-- sola pasada en VBlank y no implementa blending (BLDCNT/BLDALPHA/BLDY),
-- ni fondos afines, ni ventanas, ni mosaico -- no existe ni un #define
-- para esos registros en todo src/. El usuario reporto errores de color
-- confirmados contra GBA fisica en el logo de EA y en la pantalla de
-- seleccion de idioma. Antes de escribir una sola linea de render hay
-- que saber CUAL de esas features ausentes es la causa.
--
-- Dos mecanismos a la vez, porque uno solo no alcanza:
--
--   1. Hook de ESCRITURA sobre cada registro. Es el mecanismo principal:
--      en hardware real muchos de estos registros son WRITE-ONLY (los
--      parametros afines BG2PA-PD/BG2X/BG2Y, WIN0H-WINOUT, MOSAIC y
--      BLDY), asi que leerlos de vuelta no es confiable -- devuelve el
--      shadow interno del emulador, no lo que el hardware ve. El hook
--      captura el valor REAL escrito y, sobre todo, EN QUE SCANLINE se
--      escribio: si un registro se escribe muchas veces por frame en
--      scanlines distintos, el juego esta usando una tecnica por
--      scanline que un compositor de una sola pasada no puede
--      reproducir ni en principio.
--
--   2. Snapshot por frame de los registros que SI son legibles (DISPCNT,
--      DISPSTAT, BG0CNT-BG3CNT, BLDCNT, BLDALPHA). Da el modo de video y
--      que capas estan habilitadas.
--
-- Para mantener la salida chica, la linea de snapshot solo se emite
-- cuando algo cambia respecto del frame anterior. Las escrituras se
-- agregan por frame (cuenta + rango de scanlines + ultimo valor), no se
-- emite una linea por escritura.
--
-- Uso: EmuHawk.exe --chromeless --lua=ppu_feature_probe.lua rom.gba
--   PFP_FRAMES   cantidad de frames a correr (default 600)
--   PFP_OUT      archivo de log (default ppu_feature_probe_out.txt)
--   PFP_SHOTS    directorio para screenshots (opcional; sin esto no saca)
--   PFP_SHOT_EVERY  cada cuantos frames sacar screenshot (default 20)
--   PFP_INPUTS   CSV de secuencia de input (opcional)

local NUM_FRAMES = tonumber(os.getenv("PFP_FRAMES") or "600")
local OUT_PATH = os.getenv("PFP_OUT") or "ppu_feature_probe_out.txt"
local SHOTS_DIR = os.getenv("PFP_SHOTS")
local SHOT_EVERY = tonumber(os.getenv("PFP_SHOT_EVERY") or "20")
local INPUTS_PATH = os.getenv("PFP_INPUTS")

local out = io.open(OUT_PATH, "w")
local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

-- Registros vigilados. `w` = ancho en bits (solo para el snapshot),
-- `ro` = readable (si es false es write-only en hardware real y el
-- snapshot no es confiable; solo vale el hook de escritura).
local REGS = {
    { name = "DISPCNT",  addr = 0x04000000, w = 16, ro = true  },
    { name = "DISPSTAT", addr = 0x04000004, w = 16, ro = true  },
    { name = "BG0CNT",   addr = 0x04000008, w = 16, ro = true  },
    { name = "BG1CNT",   addr = 0x0400000A, w = 16, ro = true  },
    { name = "BG2CNT",   addr = 0x0400000C, w = 16, ro = true  },
    { name = "BG3CNT",   addr = 0x0400000E, w = 16, ro = true  },
    -- Parametros afines de BG2 (modo 1/2). Write-only.
    -- Scroll de cada capa. Agregados 2026-11-26: son WRITE-ONLY, y un
    -- scroll distinto al real desplaza una capa entera (o la saca de
    -- pantalla) sin que se note en VRAM, la paleta ni la OAM, que es
    -- exactamente el sintoma que se estaba investigando.
    { name = "BG0HOFS",  addr = 0x04000010, w = 16, ro = false },
    { name = "BG0VOFS",  addr = 0x04000012, w = 16, ro = false },
    { name = "BG1HOFS",  addr = 0x04000014, w = 16, ro = false },
    { name = "BG1VOFS",  addr = 0x04000016, w = 16, ro = false },
    { name = "BG2HOFS",  addr = 0x04000018, w = 16, ro = false },
    { name = "BG2VOFS",  addr = 0x0400001A, w = 16, ro = false },
    { name = "BG3HOFS",  addr = 0x0400001C, w = 16, ro = false },
    { name = "BG3VOFS",  addr = 0x0400001E, w = 16, ro = false },

    { name = "BG2PA",    addr = 0x04000020, w = 16, ro = false },
    { name = "BG2PB",    addr = 0x04000022, w = 16, ro = false },
    { name = "BG2PC",    addr = 0x04000024, w = 16, ro = false },
    { name = "BG2PD",    addr = 0x04000026, w = 16, ro = false },
    { name = "BG2X",     addr = 0x04000028, w = 32, ro = false },
    { name = "BG2Y",     addr = 0x0400002C, w = 32, ro = false },
    -- Parametros afines de BG3 (modo 2). Write-only.
    { name = "BG3PA",    addr = 0x04000030, w = 16, ro = false },
    { name = "BG3PB",    addr = 0x04000032, w = 16, ro = false },
    { name = "BG3PC",    addr = 0x04000034, w = 16, ro = false },
    { name = "BG3PD",    addr = 0x04000036, w = 16, ro = false },
    { name = "BG3X",     addr = 0x04000038, w = 32, ro = false },
    { name = "BG3Y",     addr = 0x0400003C, w = 32, ro = false },
    -- Ventanas. Write-only.
    { name = "WIN0H",    addr = 0x04000040, w = 16, ro = false },
    { name = "WIN1H",    addr = 0x04000042, w = 16, ro = false },
    { name = "WIN0V",    addr = 0x04000044, w = 16, ro = false },
    { name = "WIN1V",    addr = 0x04000046, w = 16, ro = false },
    { name = "WININ",    addr = 0x04000048, w = 16, ro = true  },
    { name = "WINOUT",   addr = 0x0400004A, w = 16, ro = true  },
    -- Mosaico. Write-only.
    { name = "MOSAIC",   addr = 0x0400004C, w = 16, ro = false },
    -- Blending.
    { name = "BLDCNT",   addr = 0x04000050, w = 16, ro = true  },
    { name = "BLDALPHA", addr = 0x04000052, w = 16, ro = true  },
    { name = "BLDY",     addr = 0x04000054, w = 16, ro = false },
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

-- ---------------------------------------------------------------------
-- Hook de escritura
-- ---------------------------------------------------------------------
-- Acumulador por frame: writes[name] = {n, vmin, vmax, last}
local writes = {}
local hooks_ok = 0
local hooks_failed = {}

local function make_cb(name)
    return function(addr, val, flags)
        -- VCOUNT en el instante de la escritura: dice en que scanline
        -- pasa. Clave para distinguir "se configura una vez por frame"
        -- de "se reescribe linea por linea".
        local vcount = memory.read_u16_le(0x04000006) or 0
        local e = writes[name]
        if not e then
            writes[name] = { n = 1, vmin = vcount, vmax = vcount, last = val }
        else
            e.n = e.n + 1
            if vcount < e.vmin then e.vmin = vcount end
            if vcount > e.vmax then e.vmax = vcount end
            e.last = val
        end
    end
end

for _, r in ipairs(REGS) do
    -- pcall: si este core/version de BizHawk no soporta onmemorywrite en
    -- System Bus, el probe sigue andando con solo el snapshot en vez de
    -- morirse. Se reporta cuales fallaron al final.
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
    logln("# hooks FALLIDOS (solo snapshot para estos): " .. table.concat(hooks_failed, ","))
end
logln("# frames=" .. tostring(NUM_FRAMES) .. " inputs=" .. tostring(INPUTS_PATH))
logln("# SNAP = registros legibles al final del frame (solo se emite si cambio)")
logln("# WR   = escrituras durante el frame: REG=valor xN @lineas lo..hi")
logln("")

-- ---------------------------------------------------------------------
-- Snapshot
-- ---------------------------------------------------------------------
local function snapshot()
    local parts = {}
    for _, r in ipairs(REGS) do
        if r.ro then
            local v
            if r.w == 32 then
                v = memory.read_u32_le(r.addr)
            else
                v = memory.read_u16_le(r.addr)
            end
            parts[#parts + 1] = string.format("%s=%04x", r.name, v or 0)
        end
    end
    return table.concat(parts, " ")
end

local function format_writes()
    -- Orden estable (el de REGS), no el del hash.
    local parts = {}
    for _, r in ipairs(REGS) do
        local e = writes[r.name]
        if e then
            if e.vmin == e.vmax then
                parts[#parts + 1] = string.format("%s=%04x x%d @L%d", r.name, e.last, e.n, e.vmin)
            else
                parts[#parts + 1] = string.format("%s=%04x x%d @L%d..%d", r.name, e.last, e.n, e.vmin, e.vmax)
            end
        end
    end
    return parts
end

if SHOTS_DIR then
    logln("# screenshots cada " .. tostring(SHOT_EVERY) .. " frames en " .. SHOTS_DIR)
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

    if SHOTS_DIR and (frame % SHOT_EVERY) == 0 then
        client.screenshot(string.format("%s/f%04d.png", SHOTS_DIR, frame))
    end
end

logln("")
logln("Fin en frame " .. tostring(emu.framecount()))
out:close()
client.exitCode(0)
