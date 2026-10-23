-- Rastrea, en cada ejecucion real de FUN_0802401c, el calculo real del
-- selector de evento: TABLE_A=0x8024040 (ROM), ptr=*0x8024044 (ROM,
-- apunta a un area de estado), selector_byte=*(ptr+49), y el bitmask
-- resultante TABLE_A[selector_byte*2] (16 bits) -- ver
-- docs/DECISIONS.md 2026-10-22/23: en nuestro modelo, apretar A en los
-- frames 40-42 (confirmar idioma) dispara func_0801f168(event_id=1,...)
-- que escribe 0xfc01 (bit0 set) en IWRAM 0x03004250, y func_0802401c
-- lee ese bit0 y dispara la cadena que termina en "voz 8". Sin input,
-- func_0801f168 NUNCA se llama. Este probe AHORA soporta input real
-- (mismo patron que k_byte_probe.lua/channel_state_probe.lua) para ver
-- que hace hardware real ante la MISMA secuencia de botones.
--
-- Uso: EmuHawk.exe --chromeless --lua=event_selector_probe.lua rom.gba
-- (env vars: ESP_OUT, ESP_FRAMES, ESP_MAX_HITS, ESP_INPUTS)

local NUM_FRAMES = tonumber(os.getenv("ESP_FRAMES") or "900")
local MAX_HITS = tonumber(os.getenv("ESP_MAX_HITS") or "15")
local OUT_PATH = os.getenv("ESP_OUT") or "event_selector_probe_out.txt"
local INPUTS_PATH = os.getenv("ESP_INPUTS")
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
        local table_a = memory.read_u32_le(0x08024040)
        local ptr = memory.read_u32_le(0x08024044)
        local sel_addr = ptr + 49
        local sel_byte = memory.read_u8(sel_addr)
        local bitmask = memory.read_u16_le(table_a + sel_byte * 2)
        logln(string.format("HIT #%d frame=%d table_a=0x%08x ptr=0x%08x sel_addr=0x%08x sel_byte=0x%02x bitmask=0x%04x",
            hit, emu.framecount(), table_a, ptr, sel_addr, sel_byte, bitmask))
    end
end
local ok, err = pcall(function()
    event.onmemoryexecute(on_hit, 0x0802401c, "esp_0802401c")
end)
logln("watch 0x0802401c ok=" .. tostring(ok) .. " err=" .. tostring(err))

-- Nuevo: func_0801f168, el que ESCRIBE el bitmask (ver
-- docs/DECISIONS.md 2026-10-22, "func_0801f168.c:978"). Loguea sus
-- argumentos reales de entrada (r0=event_id, r1/r2/r3) y, justo
-- despues, el valor que quedo en IWRAM 0x03004250.
local hit_f168 = 0
local f168_err_logged = false
local function on_hit_f168()
    hit_f168 = hit_f168 + 1
    if hit_f168 <= MAX_HITS then
        local okreg, r0, r1, r2, r3 = pcall(function()
            return emu.getregister("R0"), emu.getregister("R1"), emu.getregister("R2"), emu.getregister("R3")
        end)
        if okreg then
            local gate_ptr = memory.read_u32_le(0x0801f180)
            local gate_value = memory.read_u16_le(gate_ptr)
            logln(string.format("F168 #%d frame=%d entry: r0=0x%x r1=0x%x r2=0x%x r3=0x%x gate_ptr=0x%x gate_value=0x%x",
                hit_f168, emu.framecount(), r0, r1, r2, r3, gate_ptr, gate_value))
        elseif not f168_err_logged then
            f168_err_logged = true
            logln("F168 ERROR leyendo registros: " .. tostring(r0))
        end
    end
end
pcall(function()
    event.onmemoryexecute(on_hit_f168, 0x0801f168, "esp_0801f168")
end)

for frame = 0, NUM_FRAMES - 1 do
    if inputs[frame] then
        joypad.set(inputs[frame])
    end
    emu.frameadvance()
end

logln(string.format("Fin: %d llamadas a FUN_0802401c, %d llamadas a FUN_0801f168, en %d frames",
    hit, hit_f168, NUM_FRAMES))
out:close()
client.exitCode(0)
