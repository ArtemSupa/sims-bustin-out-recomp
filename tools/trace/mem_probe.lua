-- Vuelca bytes de EWRAM/IWRAM en un momento dado (tras avanzar N
-- frames), para comparar contra el estado de nuestra replica.
-- Uso: variables de entorno MEM_PROBE_ADDR (hex), MEM_PROBE_LEN,
-- MEM_PROBE_FRAMES, MEM_PROBE_OUT.
local ADDR = tonumber(os.getenv("MEM_PROBE_ADDR") or "0x02000000")
local LEN = tonumber(os.getenv("MEM_PROBE_LEN") or "64")
local NUM_FRAMES = tonumber(os.getenv("MEM_PROBE_FRAMES") or "40")
local OUT_PATH = os.getenv("MEM_PROBE_OUT") or "mem_probe_out.txt"
local out = io.open(OUT_PATH, "w")

memory.usememorydomain("System Bus")

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

local bytes = memory.readbyterange(ADDR, LEN)
local line = string.format("0x%08X (%d bytes, tras %d frames):", ADDR, LEN, NUM_FRAMES)
out:write(line .. "\n")
for i = 0, LEN - 1 do
    out:write(string.format("%02X ", bytes[i] or 0))
    if (i + 1) % 16 == 0 then out:write("\n") end
end
out:write("\n")
out:close()
client.exitCode(0)
