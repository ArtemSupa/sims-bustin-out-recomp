# HARDWARE.md

Notas de hardware y de la ROM relevantes para la recompilación de
**The Sims: Bustin' Out (GBA)**.

## Estado de verificación de la ROM

Todavía no se cargó una ROM local en `rom/baserom.gba`. Cuando esté disponible:

```sh
python tools/analysis/verify_rom.py --update
```

La primera vez con `--update` registra el SHA1 y los datos del header de la
ROM del usuario como el valor esperado (sección autogenerada más abajo, entre
los marcadores `ROM-INFO`). Corridas posteriores sin `--update` solo verifican
que la ROM presente siga calzando contra ese hash, y abortan con error si no.

No se debe volver a correr con `--update` salvo que el usuario autorice
explícitamente un cambio de versión de ROM (ver CLAUDE.md, principios 2 y 5).

<!-- ROM-INFO:START -->
### Header de la ROM (generado por `tools/analysis/verify_rom.py`)

- **Archivo:** `rom/baserom.gba`
- **SHA1 esperado:** `fb5662172fadebf4577f6f6f163741fc041c11e6`
- **Tamaño:** 16777216 bytes (16.00 MiB)
- **Título:** `THE SIMS ADV`
- **Código de juego:** `ASIE`
- **Código de fabricante:** `69`
- **Byte fijo (0x96) OK:** True
- **Versión de software:** 0
- **Checksum de header OK:** True
<!-- ROM-INFO:END -->

## Mapa de memoria del GBA

| Región   | Dirección base |
|----------|-----------------|
| BIOS     | `0x00000000`    |
| EWRAM    | `0x02000000`    |
| IWRAM    | `0x03000000`    |
| I/O      | `0x04000000`    |
| Paleta   | `0x05000000`    |
| VRAM     | `0x06000000`    |
| OAM      | `0x07000000`    |
| ROM      | `0x08000000`    |
| SRAM     | `0x0E000000`    |

## Pendiente para Fase 1

- Motor de sonido: a confirmar si es M4A/Sappy.
- Tipo de chip de guardado (SRAM / EEPROM / Flash).
- Compilador original de la ROM (patrones de prólogo/epílogo).
- Código copiado a IWRAM en runtime, tablas de punteros a funciones, datos
  mezclados con código.
