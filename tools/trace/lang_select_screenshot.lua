-- Toma una captura de pantalla del hardware REAL en la pantalla de
-- seleccion de idioma, para comparar contra sims_play (ver
-- docs/DECISIONS.md 2026-10-22, bug reportado por el usuario: banderas
-- con blanco que se ven rosadas con bordes blancos).
--
-- Uso: EmuHawk.exe --chromeless --lua=lang_select_screenshot.lua rom.gba
-- (env vars: LSS_OUT, LSS_FRAMES)

local NUM_FRAMES = tonumber(os.getenv("LSS_FRAMES") or "400")
local OUT_PATH = os.getenv("LSS_OUT") or "lang_select_real.png"

for frame = 0, NUM_FRAMES - 1 do
    emu.frameadvance()
end

client.screenshot(OUT_PATH)
console.log("Screenshot guardado en " .. OUT_PATH .. " en frame " .. tostring(emu.framecount()))
client.exitCode(0)
