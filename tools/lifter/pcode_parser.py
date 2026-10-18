"""Parsea el formato de texto que exporta ExportPcode.java (ver
tools/lifter/ghidra_scripts/ExportPcode.java) a estructuras de datos
Python simples."""

from __future__ import annotations

from dataclasses import dataclass, field


@dataclass(frozen=True)
class Varnode:
    space: str  # REG, UNIQUE, CONST, RAM, OTHER
    key: str    # nombre de registro, o el offset en hex como string
    size: int

    @staticmethod
    def parse(text: str) -> "Varnode":
        if text == "-":
            return Varnode("NONE", "", 0)
        space, key, size = text.split(":", 2)
        return Varnode(space, key, int(size))


@dataclass
class PcodeOp:
    opcode: str
    output: Varnode | None
    inputs: list[Varnode]


@dataclass
class Instruction:
    address: int
    mnemonic: str
    length: int
    ops: list[PcodeOp] = field(default_factory=list)


def parse_pcode_file(path: str) -> list[Instruction]:
    """Parsea un archivo con el p-code de UNA sola funcion (formato de
    ExportPcode.java)."""
    instructions: list[Instruction] = []
    current: Instruction | None = None

    with open(path, encoding="utf-8") as f:
        for raw_line in f:
            line = raw_line.rstrip("\n")
            if not line:
                continue
            parts = line.split(" ")
            if parts[0] == "INSN":
                _, addr_str, mnemonic, length_str = parts
                current = Instruction(
                    address=int(addr_str, 16),
                    mnemonic=mnemonic,
                    length=int(length_str),
                )
                instructions.append(current)
            elif parts[0] == "PCODE":
                if current is None:
                    raise ValueError(f"PCODE sin INSN previa: {line!r}")
                opcode = parts[1]
                output_text = parts[2]
                output = None if output_text == "-" else Varnode.parse(output_text)
                inputs = [Varnode.parse(t) for t in parts[3:]]
                current.ops.append(PcodeOp(opcode, output, inputs))
            else:
                raise ValueError(f"Linea inesperada en export de p-code: {line!r}")

    return instructions


def parse_pcode_file_multi(path: str) -> dict[int, list[Instruction]]:
    """Parsea un archivo con el p-code de VARIAS funciones (formato de
    ExportAllPcode.java, separadas por lineas "FUNCTION <direccion>")."""
    result: dict[int, list[Instruction]] = {}
    func_addr: int | None = None
    instructions: list[Instruction] = []
    current: Instruction | None = None

    def flush() -> None:
        if func_addr is not None:
            result[func_addr] = instructions

    with open(path, encoding="utf-8") as f:
        for raw_line in f:
            line = raw_line.rstrip("\n")
            if not line:
                continue
            parts = line.split(" ")
            if parts[0] == "FUNCTION":
                flush()
                func_addr = int(parts[1], 16)
                instructions = []
                current = None
            elif parts[0] == "INSN":
                _, addr_str, mnemonic, length_str = parts
                current = Instruction(
                    address=int(addr_str, 16),
                    mnemonic=mnemonic,
                    length=int(length_str),
                )
                instructions.append(current)
            elif parts[0] == "PCODE":
                if current is None:
                    raise ValueError(f"PCODE sin INSN previa: {line!r}")
                opcode = parts[1]
                output_text = parts[2]
                output = None if output_text == "-" else Varnode.parse(output_text)
                inputs = [Varnode.parse(t) for t in parts[3:]]
                current.ops.append(PcodeOp(opcode, output, inputs))
            else:
                raise ValueError(f"Linea inesperada en export de p-code: {line!r}")

    flush()
    return result
