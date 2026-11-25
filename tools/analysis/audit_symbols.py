#!/usr/bin/env python3
"""Auditoria de calidad de datos de symbols/functions.csv.

Motivo (ver docs/DECISIONS.md 2026-11-25): el crash de "voz 8", que
durante semanas se creyo un problema del modelo de ciclos, resulto ser
UN flag de modo mal puesto en este CSV (`030009b0` declarada THUMB
siendo ARM). Un barrido manual de las 32 funciones de IWRAM encontro
ademas una funcion espuria y una entrada duplicada. Este script
generaliza ese barrido a las 458 entradas, de forma reproducible.

NO modifica nada: solo reporta. Cada hallazgo hay que confirmarlo a mano
antes de tocar el CSV (principio 1 del CLAUDE.md) -- en particular los
de confianza BAJA, que tienen falsos positivos esperables.

Chequeos, ordenados por confianza:

  ERROR    Imposibles por construccion: direccion ARM no alineada a 4,
           direccion impar, tamanio <= 0, o direccion duplicada.

  ALTA     (a) El modo declarado contradice el prologo real: declarada
           THUMB pero arranca con un prologo ARM inequivoco
           (`stmdb sp!,{..}` o `mov r12,sp`), o al reves. Es exactamente
           el bug de `030009b0`.
           (b) Dos rangos que se solapan. OJO: en este juego el
           solapamiento NO siempre es un error -- hay colas compartidas
           reales, donde una direccion es un punto de entrada secundario
           al cuerpo de otra funcion (`03001c1c` dentro de
           `_user_irq_handler` es el caso confirmado). Hay que mirarlo,
           no corregirlo a ciegas.

IMPORTANTE sobre que audita esto. El lifter NO lee este CSV para
decidir modo ni tamanio: usa el cuerpo y el contexto TMode que tiene
guardados el proyecto de Ghidra. Verificado el 2026-11-25:
`func_03000024` esta declarada THUMB en el CSV y aun asi se lifteo como
ARM (correctamente), y `func_08000d94` tiene un `size_bytes` que corta
el epilogo y aun asi el C generado lo incluye. O sea:

  * Auditar `symbols/functions.csv` detecta desprolijidad de
    contabilidad, no bugs del lifter.
  * Para auditar lo que el lifter realmente ve, correr esto sobre el
    export de Ghidra (`ExportFunctionsCsv.java`), con `--csv`.

El unico momento en que el modo del CSV importa de verdad es al SEMBRAR
una funcion nueva (`SeedFunctionAt.java` / `ReseedFunctionAt.java` lo
reciben por parametro).

  MEDIA    La funcion no contiene NINGUNA instruccion de retorno en todo
           su cuerpo declarado. Puede ser legitimo (una funcion que
           termina en tail-call puro), pero tambien es la firma de un
           tamanio cortado antes de tiempo.

  BAJA     El cuerpo declarado no TERMINA en un retorno ni en un literal
           pool plausible. Muchos falsos positivos (literal pools,
           funciones con el retorno al medio); sirve para priorizar, no
           para concluir.

Uso:
    python tools/analysis/audit_symbols.py --iwram <frameN_iwram.bin>

El dump de IWRAM se obtiene corriendo test_boot con BOOT_TRACE_OUT_DIR
(no se commitea: contiene codigo de la ROM, CLAUDE.md principio 5). Sin
--iwram se auditan solo las funciones de ROM.
"""
from __future__ import annotations

import argparse
import csv
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FUNCTIONS_CSV = ROOT / "symbols" / "functions.csv"
ROM_PATH = ROOT / "rom" / "baserom.gba"

ROM_BASE = 0x08000000
IWRAM_BASE = 0x03000000


class Image:
    """Los bytes del juego, indexados por direccion real del GBA."""

    def __init__(self) -> None:
        self.regions: list[tuple[int, int, bytes]] = []

    def add(self, base: int, data: bytes) -> None:
        self.regions.append((base, base + len(data), data))

    def word(self, addr: int) -> int | None:
        for base, end, data in self.regions:
            if base <= addr and addr + 4 <= end:
                return struct.unpack_from("<I", data, addr - base)[0]
        return None

    def half(self, addr: int) -> int | None:
        for base, end, data in self.regions:
            if base <= addr and addr + 2 <= end:
                return struct.unpack_from("<H", data, addr - base)[0]
        return None

    def covers(self, addr: int) -> bool:
        return any(base <= addr < end for base, end, _ in self.regions)


# --- reconocedores de instrucciones -----------------------------------

def arm_is_prologue(w: int) -> bool:
    """`stmdb sp!,{..}` (push ARM) o `mov r12,sp` (prologo APCS de ARM-ADS,
    el compilador real de la libreria de sonido de este juego)."""
    if (w & 0x0FFF0000) == 0x092D0000:
        return True
    if w == 0xE1A0C00D:
        return True
    # `str lr,[sp,#-4]!`
    if (w & 0x0FFFFFFF) == 0x052DE004:
        return True
    return False


def arm_is_return(w: int) -> bool:
    cond = (w >> 28) & 0xF
    if cond == 0xF:
        return False
    if (w & 0x0FFFFFFF) == 0x012FFF1E:      # bx lr
        return True
    if (w & 0x0FFFFFFF) == 0x01A0F00E:      # mov pc, lr
        return True
    if (w & 0x0FFF8000) == 0x08BD8000:      # ldmia sp!, {.., pc}
        return True
    if (w & 0x0FFF0000) == 0x091B0000:      # ldmdb r11, {..}  (epilogo APCS)
        return True
    return False


def thumb_is_prologue(h: int) -> bool:
    return (h & 0xFE00) == 0xB400           # push {..}


def thumb_is_return(h: int) -> bool:
    if (h & 0xFF00) == 0xBD00:              # pop {.., pc}
        return True
    if (h & 0xFF87) == 0x4700:              # bx rN
        return True
    return False


# --- auditoria ---------------------------------------------------------

def audit(rows: list[tuple[int, str, int, str]], img: Image) -> list[tuple[str, str]]:
    findings: list[tuple[str, str]] = []

    # --- chequeos estructurales (no miran bytes) ---
    seen: dict[int, int] = {}
    for addr, mode, size, name in rows:
        if mode == "ARM" and (addr % 4) != 0:
            findings.append(("ERROR", f"{addr:08x} {name}: declarada ARM pero no esta alineada a 4 bytes"))
        if (addr % 2) != 0:
            findings.append(("ERROR", f"{addr:08x} {name}: direccion impar (ni ARM ni THUMB pueden empezar ahi)"))
        if size <= 0:
            findings.append(("ERROR", f"{addr:08x} {name}: tamanio {size}"))
        seen[addr] = seen.get(addr, 0) + 1
    for addr, n in sorted(seen.items()):
        if n > 1:
            findings.append(("ERROR", f"{addr:08x}: aparece {n} veces en el CSV"))

    ordered = sorted(rows)
    for i in range(len(ordered) - 1):
        a_addr, _, a_size, a_name = ordered[i]
        b_addr, _, _, b_name = ordered[i + 1]
        if a_addr == b_addr:
            continue
        if a_addr + a_size > b_addr:
            findings.append((
                "ALTA",
                f"{a_addr:08x} {a_name} (+{a_size} = {a_addr + a_size:08x}) se solapa con "
                f"{b_addr:08x} {b_name} -- puede ser una cola compartida legitima, revisar"))

    # --- chequeos sobre los bytes reales ---
    for addr, mode, size, name in rows:
        if not img.covers(addr):
            continue

        w0 = img.word(addr & ~3) if (addr % 4) == 0 else None
        h0 = img.half(addr)

        # ALTA: el prologo contradice el modo declarado.
        if mode == "THUMB" and w0 is not None and arm_is_prologue(w0):
            findings.append((
                "ALTA",
                f"{addr:08x} {name}: declarada THUMB pero empieza con prologo ARM "
                f"({w0:08x}) -- mismo bug que 030009b0"))
        elif mode == "ARM" and w0 is not None and not arm_is_prologue(w0) \
                and h0 is not None and thumb_is_prologue(h0):
            findings.append((
                "ALTA",
                f"{addr:08x} {name}: declarada ARM pero empieza con `push` THUMB ({h0:04x})"))

        # MEDIA / BAJA: retornos dentro del cuerpo declarado.
        returns: list[int] = []
        if mode == "ARM":
            for off in range(0, size - 3, 4):
                w = img.word(addr + off)
                if w is not None and arm_is_return(w):
                    returns.append(off)
        else:
            for off in range(0, size - 1, 2):
                h = img.half(addr + off)
                if h is not None and thumb_is_return(h):
                    returns.append(off)

        if not returns:
            findings.append((
                "MEDIA",
                f"{addr:08x} {name} ({mode}, {size}B): sin ninguna instruccion de retorno "
                f"en el cuerpo declarado"))
        else:
            step = 4 if mode == "ARM" else 2
            last_insn_off = size - step
            # Tolerancia: un literal pool al final es normal, asi que se
            # acepta el retorno en cualquier punto de los ultimos 20 bytes.
            if last_insn_off - returns[-1] > 20:
                findings.append((
                    "BAJA",
                    f"{addr:08x} {name} ({mode}, {size}B): el ultimo retorno esta en +{returns[-1]}, "
                    f"a {last_insn_off - returns[-1]} bytes del final"))

    return findings


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--iwram", default=None, help="Dump de IWRAM (frameN_iwram.bin de test_boot)")
    ap.add_argument("--rom", default=str(ROM_PATH))
    ap.add_argument("--csv", default=str(FUNCTIONS_CSV))
    ap.add_argument("--level", default="BAJA", choices=["ERROR", "ALTA", "MEDIA", "BAJA"],
                    help="Confianza minima a reportar (default: todo)")
    args = ap.parse_args()

    img = Image()
    rom = Path(args.rom)
    if rom.exists():
        img.add(ROM_BASE, rom.read_bytes())
    else:
        print(f"AVISO: no se encontro la ROM en {rom}; no se auditan las funciones de ROM", file=sys.stderr)
    if args.iwram:
        iw = Path(args.iwram)
        if not iw.exists():
            print(f"ERROR: no existe {iw}", file=sys.stderr)
            return 1
        img.add(IWRAM_BASE, iw.read_bytes())
    else:
        print("AVISO: sin --iwram, no se auditan las funciones de IWRAM (0x03xxxxxx)", file=sys.stderr)

    with open(args.csv, newline="") as f:
        rows = [(int(r["address"], 16), r["mode"], int(r["size_bytes"]), r["name"])
                for r in csv.DictReader(f)]

    findings = audit(rows, img)

    order = {"ERROR": 0, "ALTA": 1, "MEDIA": 2, "BAJA": 3}
    cutoff = order[args.level]
    shown = [f for f in findings if order[f[0]] <= cutoff]
    shown.sort(key=lambda f: (order[f[0]], f[1]))

    counts: dict[str, int] = {}
    for level, _ in findings:
        counts[level] = counts.get(level, 0) + 1

    print(f"Auditadas {len(rows)} entradas de {args.csv}\n")
    for level in ("ERROR", "ALTA", "MEDIA", "BAJA"):
        if counts.get(level):
            print(f"  {level:6s} {counts[level]}")
    print()
    cur = None
    for level, msg in shown:
        if level != cur:
            print(f"\n=== {level} ===")
            cur = level
        print(f"  {msg}")

    # Solo ERROR y ALTA ameritan salir con codigo distinto de 0: son los
    # que no pueden ser falsos positivos legitimos.
    return 1 if (counts.get("ERROR", 0) or counts.get("ALTA", 0)) else 0


if __name__ == "__main__":
    sys.exit(main())
