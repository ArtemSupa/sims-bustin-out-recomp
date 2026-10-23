-- Rastrea, en cada ejecucion real de FUN_0802401c, el calculo real del
-- selector de evento: TABLE_A=0x8024040 (ROM), ptr=*0x8024044 (ROM,
-- apunta a un area de estado), selector_byte=*(ptr+49), y el bitmask
-- resultante TABLE_A[selector_byte*2] (16 bits) -- ver
-- docs/DECISIONS.md 2026-10-22: en nuestro modelo, la UNICA llamada
-- antes del crash tiene selector_byte=0 -> bitmask=0xfc01 (bit0 set),
-- lo que dispara func_08040ffc (la cadena que termina en "voz 8").
-- Hardware real NUNCA llama a func_08040ffc (confirmado,
-- voice_alloc_probe.lua) -- este probe busca el selector_byte real en
-- las primeras llamadas para ver si difiere.
--
-- Uso: EmuHawk.exe --chromeless --lua=event_selector_probe.lua rom.gba
-- (env vars: ESP_OUT, ESP_FRAMES, ESP_MAX_HITS)

local NUM_FRAMES = tonumber(os.getenv("ESP_FRAMES") or "900")
local MAX_HITS = tonumber(os.getenv("ESP_MAX_HITS") or "15")
local OUT_PATH = os.getenv("ESP_OUT") or "event_selector_probe_out.txt"
local out = io.open(OUT_PATH, "w")

local function logln(s)
    out:write(s .. "\n")
    out:flush()
end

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

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

logln(string.format("Fin: %d llamadas totales a FUN_0802401c en %d frames (de las cuales las primeras %d se loguearon en detalle)",
    hit, NUM_FRAMES, MAX_HITS))
out:close()
client.exitCode(0)
