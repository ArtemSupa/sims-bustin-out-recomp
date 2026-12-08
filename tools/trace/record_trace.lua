-- Harness headless de BizHawk (core mGBA) para la Fase 2: avanza N frames
-- aplicando una secuencia de input opcional, y por cada frame vuelca bytes
-- crudos de EWRAM/IWRAM/VRAM/PALRAM/OAM + un screenshot PNG a un
-- directorio de scratch. Un script Python separado (build_trace.py)
-- calcula los hashes y genera la traza final -- este script nunca escribe
-- directamente en tests/golden/, y los dumps crudos nunca se commitean
-- (contienen datos derivados de la ROM, ver CLAUDE.md principio 5).
--
-- Config leida de la variable de entorno TRACE_CONFIG_PATH: un archivo de
-- texto con lineas "clave=valor":
--   num_frames=120
--   out_dir=C:\ruta\de\scratch
--   inputs=C:\ruta\a\inputs.csv   (opcional; ver formato en run_trace.py)
--
-- Uso: EmuHawk.exe --chromeless --lua=record_trace.lua rom.gba
--      (con TRACE_CONFIG_PATH seteada en el entorno del proceso)

local function read_config()
    local cfg_path = os.getenv("TRACE_CONFIG_PATH")
    if not cfg_path then
        error("TRACE_CONFIG_PATH no esta seteada en el entorno")
    end
    local f = io.open(cfg_path, "r")
    if not f then
        error("No se pudo abrir TRACE_CONFIG_PATH: " .. cfg_path)
    end
    local cfg = {}
    for line in f:lines() do
        local k, v = line:match("^([%w_]+)=(.*)$")
        if k then cfg[k] = v end
    end
    f:close()
    return cfg
end

-- Botones validos para joypad.set en el core GBA de BizHawk.
local BUTTON_NAMES = { "Up", "Down", "Left", "Right", "A", "B", "L", "R", "Select", "Start" }

local function read_inputs(path)
    -- CSV: frame,Up,Down,Left,Right,A,B,L,R,Select,Start (0/1 por boton).
    -- Devuelve una tabla frame -> {boton = bool}.
    local inputs = {}
    if not path or path == "" then
        return inputs
    end
    local f = io.open(path, "r")
    if not f then
        error("No se pudo abrir el archivo de inputs: " .. path)
    end
    f:read("*l") -- descarta la linea de encabezado
    for line in f:lines() do
        local fields = {}
        for field in line:gmatch("[^,]+") do
            fields[#fields + 1] = field
        end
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

local cfg = read_config()
local num_frames = tonumber(cfg.num_frames)
local every = tonumber(cfg.every) or 1
local out_dir = cfg.out_dir
local inputs = read_inputs(cfg.inputs)

memory.usememorydomain("System Bus")

local REGIONS = {
    { name = "ewram", addr = 0x02000000, size = 0x40000 },
    { name = "iwram", addr = 0x03000000, size = 0x8000 },
    { name = "vram", addr = 0x06000000, size = 0x18000 },
    { name = "palram", addr = 0x05000000, size = 0x400 },
    { name = "oam", addr = 0x07000000, size = 0x400 },
}

local function dump_region(region, frame)
    local bytes = memory.readbyterange(region.addr, region.size)
    local path = out_dir .. "\\frame" .. frame .. "_" .. region.name .. ".bin"
    local f = io.open(path, "wb")
    local chars = {}
    for i = 0, region.size - 1 do
        chars[i + 1] = string.char(bytes[i] or 0)
    end
    f:write(table.concat(chars))
    f:close()
end

for frame = 0, num_frames - 1 do
    if inputs[frame] then
        -- Sin indice de player: el core de GBA es de un solo jugador y
        -- joypad.set(buttons, 1) no tiene efecto (KEYINPUT no cambia);
        -- confirmado con un diagnostico contra el registro real.
        joypad.set(inputs[frame])
    end

    emu.frameadvance()

    -- `every` (opcional, default 1): volcar 1 de cada N frames. Un
    -- volcado completo son ~500 KB por frame, asi que una corrida larga
    -- llena varios GB cuando lo que se quiere mirar son unos pocos
    -- frames. Misma idea y mismo muestreo que BOOT_TRACE_EVERY de
    -- tests/runtime/test_boot.c, para poder correr los dos lados con el
    -- mismo N y comparar frame contra frame.
    if every <= 1 or (frame % every) == 0 then
        for _, region in ipairs(REGIONS) do
            dump_region(region, frame)
        end
        client.screenshot(out_dir .. "\\frame" .. frame .. "_screen.png")
    end
end

client.exitCode(0)
