-- Rastrea, en hardware REAL, cada ejecucion de la instruccion
-- "mov lr,pc; bx r6" del mixer (ROM 0x03000ddc) -- el sitio real
-- donde se retira un canal de tipo 8/10 saltando a traves de
-- FUN_030009b0/FUN_030004da hacia la cola compartida de
-- _user_irq_handler (ver docs/DECISIONS.md 2026-10-29, "voz 8").
--
-- El registro r12 en ESTE instante exacto es el indice que
-- _user_irq_handler usara despues en su propia tabla de 13
-- sub-handlers -- nuestro modelo lo calcula como 0xc4 (invalido,
-- causa el crash) para el canal de SFX de "confirmar idioma". Este
-- probe mide el valor REAL de r0/r1/r2/r3/r12/lr en cada hit real,
-- para comparar directo contra BizHawk sin inventar nada.
--
-- Uso: EmuHawk.exe --chromeless --lua=mixer_retire_probe.lua rom.gba
-- (env vars: MRP_OUT, MRP_FRAMES, MRP_MAX_HITS, MRP_INPUTS)

local NUM_FRAMES = tonumber(os.getenv("MRP_FRAMES") or "900")
local MAX_HITS = tonumber(os.getenv("MRP_MAX_HITS") or "200")
local OUT_PATH = os.getenv("MRP_OUT") or "mixer_retire_probe_out.txt"
local INPUTS_PATH = os.getenv("MRP_INPUTS")
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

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
        local buttons = {}
        for i, name in ipairs(BUTTON_NAMES) do
            buttons[name] = fields[i + 1] == "1"
        end
        inputs[frame] = buttons
    end
    f:close()
    return inputs
end
local inputs = read_inputs(INPUTS_PATH)

memory.usememorydomain("System Bus")

local hit = 0
local function on_hit()
    hit = hit + 1
    if hit <= MAX_HITS then
        logln(string.format("HIT #%d frame=%d", hit, emu.framecount()))
        local ok, regs = pcall(emu.getregisters)
        if ok and type(regs) == "table" then
            for k, v in pairs(regs) do
                logln("  " .. tostring(k) .. " = " .. string.format("0x%x", v))
            end
            -- Campos reales del struct de canal (ver docs/DECISIONS.md
            -- 2026-10-29): R7 es el puntero real al canal que el mixer
            -- esta procesando en este momento. pos(+8)/end(+0xc)/
            -- local34(+0x14) alimentan la division real (swi Div) cuyo
            -- resultado termina en r2 -- el registro que corrompe IE.
            local chan = regs["R7"]
            if chan then
                local okf, pos, endp, local34, voice, pan, f0, f3 = pcall(function()
                    return memory.read_u32_le(chan + 0x8),
                           memory.read_u32_le(chan + 0xc),
                           memory.read_u32_le(chan + 0x14),
                           memory.read_u8(chan + 0x20),
                           memory.read_u8(chan + 0x21),
                           memory.read_u8(chan + 0x0),
                           memory.read_u8(chan + 0x3)
                end)
                if okf then
                    logln(string.format(
                        "  CHAN=0x%x pos(+8)=0x%x end(+0xc)=0x%x end-pos=0x%x (mod4=%d) local34(+0x14)=0x%x voice(+0x20)=%d pan(+0x21)=%d f0=%d f3=%d",
                        chan, pos, endp, (endp - pos) & 0xFFFFFFFF, (endp - pos) % 4, local34, voice, pan, f0, f3))
                else
                    logln("  CHAN read ERROR: " .. tostring(pos))
                end
            end
        else
            logln("  (no se pudieron leer registros: " .. tostring(regs) .. ")")
        end
    end
end
local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, 0x03000ddc, "mrp_mixer_retire")
end)
logln("watch 0x03000ddc ok=" .. tostring(ok) .. " err=" .. tostring(err))

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

logln(string.format("Fin: %d hits en 0x03000ddc en %d frames", hit, NUM_FRAMES))
out:close()
client.exitCode(0)
