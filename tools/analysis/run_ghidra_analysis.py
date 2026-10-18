#!/usr/bin/env python3
"""Corre el analizador headless de Ghidra sobre rom/baserom.gba: define el
procesador ARMv4T, importa la ROM en 0x08000000, agrega el resto del mapa de
memoria del GBA (pre-script SetupGbaMemoryMap.py) y exporta la lista de
funciones detectadas a symbols/functions.csv (post-script
ExportFunctionsCsv.py).

Uso:
    python tools/analysis/run_ghidra_analysis.py [--ghidra-dir RUTA] [--overwrite]

Requiere la variable de entorno GHIDRA_INSTALL_DIR, o que Ghidra esté en la
ruta por defecto (C:\\ghidra en Windows, /opt/ghidra en otros sistemas), o
pasar --ghidra-dir explícitamente.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM_PATH = ROOT / "rom" / "baserom.gba"
SCRIPT_DIR = ROOT / "tools" / "analysis" / "ghidra_scripts"
PROJECT_DIR = ROOT / "build" / "ghidra"
PROJECT_NAME = "sims_bustin_out"
OUTPUT_CSV = ROOT / "symbols" / "functions.csv"


def default_ghidra_dir() -> Path:
    env = os.environ.get("GHIDRA_INSTALL_DIR")
    if env:
        return Path(env)
    if sys.platform.startswith("win"):
        return Path("C:/ghidra")
    return Path("/opt/ghidra")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ghidra-dir", default=None, help="Directorio de instalación de Ghidra")
    parser.add_argument(
        "--overwrite",
        action="store_true",
        help="Sobreescribe el programa ya importado en el proyecto de Ghidra, si existe",
    )
    parser.add_argument(
        "--iwram-dump",
        default=None,
        help=(
            "Ruta a un dump binario de IWRAM (32768 bytes, formato de "
            "tools/trace/run_trace.py --keep-scratch, archivo frameN_iwram.bin). "
            "Si se pasa, reemplaza el bloque IWRAM vacío por esta captura real "
            "y siembra el manejador de interrupciones de usuario (0x03007FFC) "
            "como entry point adicional — encuentra código copiado a IWRAM en "
            "runtime que no existe en la ROM estática."
        ),
    )
    args = parser.parse_args()

    ghidra_dir = Path(args.ghidra_dir) if args.ghidra_dir else default_ghidra_dir()
    script_name = "analyzeHeadless.bat" if sys.platform.startswith("win") else "analyzeHeadless"
    analyzer = ghidra_dir / "support" / script_name

    if not analyzer.exists():
        print(f"ERROR: no se encontró {analyzer}", file=sys.stderr)
        print(
            "Especificar --ghidra-dir o la variable de entorno GHIDRA_INSTALL_DIR.",
            file=sys.stderr,
        )
        return 1

    if not ROM_PATH.exists():
        print(f"ERROR: no se encontró la ROM en {ROM_PATH}", file=sys.stderr)
        return 1

    PROJECT_DIR.mkdir(parents=True, exist_ok=True)
    OUTPUT_CSV.parent.mkdir(parents=True, exist_ok=True)

    cmd = [
        str(analyzer),
        str(PROJECT_DIR),
        PROJECT_NAME,
        "-import", str(ROM_PATH),
        "-processor", "ARM:LE:32:v4t",
        "-loader", "BinaryLoader",
        "-loader-baseAddr", "0x08000000",
        "-loader-blockName", "ROM",
        "-preScript", "DisableAggressiveFunctionSearch.java",
        "-preScript", "SetupGbaMemoryMap.java",
    ]
    if args.iwram_dump:
        iwram_dump = Path(args.iwram_dump).resolve()
        if not iwram_dump.exists():
            print(f"ERROR: no se encontró el dump de IWRAM en {iwram_dump}", file=sys.stderr)
            return 1
        cmd += ["-preScript", "ImportIwramSnapshot.java", str(iwram_dump)]
    cmd += [
        "-preScript", "SeedEntryPoint.java",
    ]
    if args.iwram_dump:
        cmd += ["-preScript", "SeedIwramHandler.java"]
    cmd += [
        "-postScript", "ExportFunctionsCsv.java", str(OUTPUT_CSV),
        "-scriptPath", str(SCRIPT_DIR),
    ]
    if args.overwrite:
        cmd.append("-overwrite")

    print("Ejecutando:", " ".join(cmd))
    result = subprocess.run(cmd)
    return result.returncode


if __name__ == "__main__":
    sys.exit(main())
