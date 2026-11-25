-- Sonda del "salto compartido" del motor de audio: averigua si hardware
-- REAL ejecuta la cadena que en nuestra simulacion termina en
-- dispatch_call(0x00000000) ("voz 8"), y con que registros.
--
-- Motivo (ver docs/DECISIONS.md 2026-11-23): en 0x030004dc hay un
-- `bl` cuyo destino se calcula como `lr + 0xe3c` -- un despacho RELATIVO
-- A LA POSICION del llamador, no una direccion fija. Con lr=0x03000de0
-- (el unico sitio real donde el mixer llama a esta voz) da 0x03001c1c.
--
-- Nuestro C generado muestra que el codigo en 0x03001c1c es la cola de
-- un barrido de prioridad de IRQ desenrollado: `r12 = 0` y despues,
-- repetido, "testear bit -> si no, r12 += 4", con r12 como offset en la
-- tabla de 13 sub-handlers. El `r12 = 0` que lo inicializa esta ANTES de
-- 0x03001c1c, asi que entrar directo ahi hereda el r12 del mixer (0xc4
-- en nuestra simulacion), cae fuera de la tabla y lee un 0.
--
-- Lo que hay que saber de hardware real, y que ninguna sesion anterior
-- midio directamente:
--   1. żEjecuta hardware real 0x030004dc alguna vez?
--   2. Si si, żcon que lr? (o sea, ża que direccion salta de verdad?)
--   3. żEjecuta 0x03001c1c, y con que r12?
-- Si el r12 real es chico (0..48, dentro de la tabla de 13 entradas),
-- entonces nuestro 0xc4 es el bug y hay que buscar por que difiere. Si
-- hardware real nunca pasa por ahi, entonces el flujo diverge antes.
--
-- Uso: EmuHawk.exe --chromeless --lua=shared_tail_probe.lua rom.gba
--   STP_FRAMES  frames a correr (default 900)
--   STP_OUT     archivo de log (default shared_tail_probe_out.txt)
--   STP_INPUTS  CSV de secuencia de input (opcional)
--   STP_MAX_LOG maximo de eventos logueados por direccion (default 24)

local NUM_FRAMES = tonumber(os.getenv("STP_FRAMES") or "900")
local OUT_PATH = os.getenv("STP_OUT") or "shared_tail_probe_out.txt"
local INPUTS_PATH = os.getenv("STP_INPUTS")
local MAX_LOG = tonumber(os.getenv("STP_MAX_LOG") or "24")

local out = io.open(OUT_PATH, "w")
local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

-- Direcciones de interes. El nombre es el que usa docs/PROGRESS.md.
-- Se pueden pasar otras con STP_ADDRS="nombre@hex,nombre@hex,..." para
-- reusar esta sonda en cualquier pregunta del tipo "żhardware real
-- ejecuta esta direccion, y con que registros?".
local WATCH = {
    { name = "030004dc_bl_lr+0xe3c", addr = 0x030004dc },
    { name = "03001c1c_cola_comp",   addr = 0x03001c1c },
    { name = "03001ba0_irq_handler", addr = 0x03001ba0 },
    { name = "030009b0_voz8_slot",   addr = 0x030009b0 },
    { name = "03000c48_mixer",       addr = 0x03000c48 },
}

local addrs_env = os.getenv("STP_ADDRS")
if addrs_env and addrs_env ~= "" then
    WATCH = {}
    for item in addrs_env:gmatch("[^,]+") do
        local name, hex = item:match("^%s*(.-)%s*@%s*(%x+)%s*$")
        if not name then error("STP_ADDRS mal formado en: " .. item) end
        WATCH[#WATCH + 1] = { name = name, addr = tonumber(hex, 16) }
    end
end

local counts = {}
local logged = {}
for _, w in ipairs(WATCH) do
    counts[w.name] = 0
    logged[w.name] = 0
end

local hooks_ok, hooks_failed = 0, {}

-- OJO (leccion ya documentada): emu.getregister("R14") NO es un nombre
-- valido de registro para este core y falla en silencio. Hay que usar
-- emu.getregisters() y sacar los campos del diccionario.
local function regs_str()
    local r = emu.getregisters()
    local function g(...)
        for _, k in ipairs({ ... }) do
            if r[k] ~= nil then return r[k] end
        end
        return nil
    end
    local r12 = g("R12", "r12", "R12 (IP)")
    local lr  = g("R14", "r14", "R14 (LR)", "LR")
    local pc  = g("R15", "r15", "R15 (PC)", "PC")
    local r0  = g("R0", "r0")
    local r1  = g("R1", "r1")
    local r2  = g("R2", "r2")
    local r6  = g("R6", "r6")
    if not g_dumped_regnames then
        g_dumped_regnames = true
        local names = {}
        for k, _ in pairs(r) do names[#names + 1] = tostring(k) end
        table.sort(names)
        logln("# nombres de registro que expone este core: " .. table.concat(names, ","))
    end
    return string.format("r0=%s r1=%s r2=%s r6=%s r12=%s lr=%s pc=%s",
        r0 and string.format("%08X", r0) or "?",
        r1 and string.format("%08X", r1) or "?",
        r2 and string.format("%08X", r2) or "?",
        r6 and string.format("%08X", r6) or "?",
        r12 and string.format("%08X", r12) or "?",
        lr and string.format("%08X", lr) or "?",
        pc and string.format("%08X", pc) or "?")
end

local function make_cb(name)
    return function()
        counts[name] = counts[name] + 1
        if logged[name] < MAX_LOG then
            logged[name] = logged[name] + 1
            logln(string.format("[%s] #%d frame=%d %s",
                name, counts[name], emu.framecount(), regs_str()))
        end
    end
end

for _, w in ipairs(WATCH) do
    local ok = pcall(function()
        event.onmemoryexecute(make_cb(w.name), w.addr, "System Bus")
    end)
    if ok then hooks_ok = hooks_ok + 1 else hooks_failed[#hooks_failed + 1] = w.name end
end

logln(string.format("# hooks de ejecucion: %d/%d", hooks_ok, #WATCH))
if #hooks_failed > 0 then
    logln("# FALLIDOS: " .. table.concat(hooks_failed, ","))
end
logln("# frames=" .. tostring(NUM_FRAMES) .. " inputs=" .. tostring(INPUTS_PATH))
logln("# max " .. tostring(MAX_LOG) .. " eventos logueados por direccion; el conteo total va al final")
logln("")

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

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then joypad.set(inputs[frame]) end
    emu.frameadvance()
end

logln("")
logln("=== CONTEOS TOTALES en " .. tostring(NUM_FRAMES) .. " frames ===")
for _, w in ipairs(WATCH) do
    logln(string.format("%-26s %d", w.name, counts[w.name]))
end
out:close()
client.exitCode(0)
