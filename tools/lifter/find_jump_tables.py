#!/usr/bin/env python3
"""Detector estatico de tablas de salto (ver docs/DECISIONS.md: lecciones
de MinishCapRecomp/gbarecomp -- "la mayoria del trabajo manual de
descubrir direcciones es sintoma de que el analizador no reconoce el
idioma canonico de tabla de salto"). En vez de esperar a que
`dispatch_call()` aborte una direccion a la vez durante el juego real,
escanea TODO `generated/*.c` ya lifteado buscando el patron textual que
nuestro lifter emite para "leer una tabla de punteros a funcion e
indexarla":

    rBASE = mem_read32(CONST)              # tabla (o puntero a la tabla)
    idx   = rINDEX << N                    # N=2 (palabras) o 1 (halfword)
    addr  = rBASE + idx
    rTGT  = mem_read32(addr)
    pc    = rTGT & 0xfffffffe               # (opcional, enmascara bit thumb)
    dispatch_call(cpu, pc)

Es puro ANALISIS ESTATICO de texto -- no toca generated/, no toca
Ghidra, no siembra nada en symbols/functions.csv. Solo REPORTA
candidatos (archivo, linea, direccion de CONST, shift). Resolver el
valor real de la tabla (leer CONST en tiempo de ejecucion, porque puede
vivir en IWRAM/EWRAM poblada por una copia de arranque, no directo en
ROM) y las direcciones candidatas que contiene es tarea de
`resolve_jump_table.py` (separado, a proposito: ese SI necesita correr
el emulador).

Uso:
    python tools/lifter/find_jump_tables.py
    python tools/lifter/find_jump_tables.py --file generated/func_03000c48.c
"""
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GENERATED_DIR = ROOT / "generated"

RE_REG_FROM_CONST = re.compile(
    r"^\s*(?:uint32_t\s+)?(cpu->\w+|u_\w+)\s*=\s*\(uint32_t\)\(mem_read32\(UINT32_C\((0x[0-9a-fA-F]+)\)\)\);\s*$"
)
RE_REG_FROM_MEMVAR = re.compile(
    r"^\s*(?:uint32_t\s+)?(cpu->\w+|u_\w+)\s*=\s*\(uint32_t\)\(mem_read32\((u_\w+|cpu->\w+)\)\);\s*$"
)
RE_SHIFT = re.compile(
    r"^\s*(?:uint32_t\s+)?(u_\w+)\s*=\s*\(uint32_t\)\((cpu->\w+)\s*<<\s*UINT32_C\((0x[0-9a-fA-F]+)\)\);\s*$"
)
RE_ADD = re.compile(
    r"^\s*(?:uint32_t\s+)?(u_\w+)\s*=\s*\(uint32_t\)\((cpu->\w+|u_\w+)\s*\+\s*(cpu->\w+|u_\w+)\);\s*$"
)
RE_MASK_PC = re.compile(
    r"^\s*cpu->pc\s*=\s*\(uint32_t\)\((cpu->\w+)\s*&\s*UINT32_C\(0xfffffffe\)\);\s*$"
)
RE_DIRECT_PC = re.compile(r"^\s*cpu->pc\s*=\s*\(uint32_t\)\((cpu->\w+)\);\s*$")
RE_DISPATCH = re.compile(r"^\s*dispatch_call\(cpu, cpu->pc\);\s*$")


@dataclass
class Candidate:
    file: str
    func_addr: str
    dispatch_line: int
    base_const_addr: str
    shift_amount: str
    base_line: int


def analyze_file(path: Path) -> list[Candidate]:
    lines = path.read_text(encoding="utf-8").splitlines()
    func_addr = path.stem.replace("func_", "")

    # Estado por variable (registro o temporal): de donde salio su valor.
    # "const": vino de mem_read32(CONST) -- guarda CONST.
    # "memvar": vino de mem_read32(otra variable) -- guarda esa variable.
    # "shift": vino de (reg << N) -- guarda (reg_fuente, N).
    # "add": vino de (a + b) -- guarda (a, b).
    defs: dict[str, tuple] = {}
    candidates: list[Candidate] = []

    for i, line in enumerate(lines):
        m = RE_REG_FROM_CONST.match(line)
        if m:
            defs[m.group(1)] = ("const", m.group(2), i)
            continue
        m = RE_SHIFT.match(line)
        if m:
            defs[m.group(1)] = ("shift", m.group(2), m.group(3), i)
            continue
        m = RE_ADD.match(line)
        if m:
            defs[m.group(1)] = ("add", m.group(2), m.group(3), i)
            continue
        m = RE_REG_FROM_MEMVAR.match(line)
        if m:
            defs[m.group(1)] = ("memvar", m.group(2), i)
            continue
        m = RE_MASK_PC.match(line) or RE_DIRECT_PC.match(line)
        if m:
            defs["cpu->pc"] = ("alias", m.group(1), i)
            continue
        if RE_DISPATCH.match(line):
            cand = resolve_dispatch(defs, i, func_addr, path.name)
            if cand:
                candidates.append(cand)

    return candidates


def resolve_dispatch(defs: dict, dispatch_line: int, func_addr: str, filename: str) -> Candidate | None:
    pc_def = defs.get("cpu->pc")
    if not pc_def or pc_def[0] != "alias":
        return None
    reg = pc_def[1]
    tgt_def = defs.get(reg)
    if not tgt_def or tgt_def[0] != "memvar":
        return None
    addr_var = tgt_def[1]
    addr_def = defs.get(addr_var)
    if not addr_def or addr_def[0] != "add":
        return None
    a, b = addr_def[1], addr_def[2]
    # Uno de los dos operandos del add debe ser el shift del indice, el
    # otro debe resolver (directo o indirecto) a un mem_read32(CONST).
    for shift_candidate, base_candidate in ((a, b), (b, a)):
        shift_def = defs.get(shift_candidate)
        if not shift_def or shift_def[0] != "shift":
            continue
        base_def = defs.get(base_candidate)
        if not base_def:
            continue
        if base_def[0] == "const":
            return Candidate(
                file=filename, func_addr=func_addr, dispatch_line=dispatch_line + 1,
                base_const_addr=base_def[1], shift_amount=shift_def[2], base_line=base_def[2] + 1,
            )
    return None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--file", type=Path, default=None, help="Analizar un solo archivo (default: todo generated/)")
    args = ap.parse_args()

    files = [args.file] if args.file else sorted(GENERATED_DIR.glob("func_*.c"))
    if not files:
        print(f"No hay archivos en {GENERATED_DIR} -- correr tools/lifter/lift_all.py primero.", file=sys.stderr)
        return 1

    all_candidates: list[Candidate] = []
    for f in files:
        if not f.exists():
            print(f"ERROR: {f} no existe", file=sys.stderr)
            return 1
        all_candidates.extend(analyze_file(f))

    print(f"=== {len(all_candidates)} candidato(s) de tabla de salto en {len(files)} archivo(s) ===\n")
    for c in all_candidates:
        print(f"{c.file} (func_{c.func_addr}): linea {c.dispatch_line} "
              f"dispatch_call <- tabla en {c.base_const_addr} (leida en linea {c.base_line}), "
              f"shift {c.shift_amount}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
