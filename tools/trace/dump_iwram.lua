-- Volca la IWRAM entera (32 KB) de hardware real a un binario, despues de
-- correr N frames (opcionalmente con una secuencia de input grabada).
--
-- Para que sirve: alimentar tools/analysis/audit_self_modifying.py, que
-- compara ese volcado contra la imagen original de la ROM y reporta cada
-- palabra de CODIGO que el juego reescribio en runtime.
--
-- Por que importa: una recompilacion estatica congela el codigo tal como
-- estaba cuando se analizo, asi que el codigo automodificante le miente.
-- Paso de verdad (2026-12-08): el handler del IRQ de Timer1 del motor de
-- sonido se escribe un `bx lr` encima para desactivar su propia cola de un
-- solo uso -- la que programa el periodo definitivo del reloj de muestreo
-- -- y nuestro Ghidra se habia sembrado desde un volcado tomado DESPUES de
-- ese auto-parche. Resultado: la ultima parte de cada buffer de audio no se
-- reproducia nunca. Ver docs/DECISIONS.md.
--
-- CUANTOS FRAMES: cuanto mas lejos llegue la partida, mas auto-parches ya
-- ocurrieron y mas completa es la auditoria. Conviene pasarle un CSV de
-- input real (por ejemplo el que graba tools/jugar_y_grabar.bat) y dejarlo
-- correr bastante.
--
-- Uso: EmuHawk.exe --chromeless --lua=dump_iwram.lua rom.gba
--   DI_FRAMES  frames a correr antes de volcar (default 400)
--   DI_OUT     archivo de salida (default iwram.bin)
--   DI_INPUTS  CSV de secuencia de input (opcional)

local NUM_FRAMES = tonumber(os.getenv("DI_FRAMES") or "400")
local OUT_PATH = os.getenv("DI_OUT") or "iwram.bin"
local INPUTS_PATH = os.getenv("DI_INPUTS")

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
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

memory.usememorydomain("IWRAM")
local out = io.open(OUT_PATH, "wb")
for i = 0, 0x8000 - 1 do
    out:write(string.char(memory.read_u8(i) or 0))
end
out:close()
client.exit()
