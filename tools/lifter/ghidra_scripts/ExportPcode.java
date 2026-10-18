// Post-script de Ghidra headless: exporta el P-code (la representacion
// intermedia que usa el propio decompilador de Ghidra, no el ensamblador
// crudo) de una funcion, instruccion por instruccion, en un formato de
// texto simple para que el lifter (tools/lifter/lift.py) lo traduzca a C.
//
// Se usa P-code en vez de reparsear texto de ensamblador porque ya viene
// resuelto (modos de direccionamiento, extension de signo, como afecta
// cada instruccion a los flags) y es uniforme entre ARM y Thumb -- evita
// reimplementar esa logica a mano y es mucho menos fragil que parsear
// strings de operandos.
//
// Formato de salida (texto plano, una funcion):
//   INSN <direccion> <mnemonico> <largo_en_bytes>
//   PCODE <opcode> <salida_o_-> <entrada1> <entrada2> ...
//   ...
// Los varnodes se codifican como:
//   REG:<nombre>              (ej. REG:r0)
//   UNIQUE:<offset>:<tamano>  (temporal del propio pcode, no persiste
//                              entre instrucciones)
//   CONST:<valor>:<tamano>
//   RAM:<direccion>:<tamano>  (acceso directo a una direccion de memoria,
//                              poco comun fuera de LOAD/STORE)
//
// Uso: -postScript ExportPcode.java <direccion_hex> <ruta_salida.txt>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.pcode.PcodeOp;
import ghidra.program.model.pcode.Varnode;

import java.io.FileWriter;
import java.io.PrintWriter;

public class ExportPcode extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            throw new RuntimeException("Uso: <direccion_hex> <ruta_salida>");
        }
        Address addr = currentProgram.getAddressFactory().getAddress(args[0]);
        Function func = currentProgram.getFunctionManager().getFunctionAt(addr);
        if (func == null) {
            throw new RuntimeException("No hay funcion en " + args[0]);
        }

        try (PrintWriter pw = new PrintWriter(new FileWriter(args[1]))) {
            InstructionIterator it = currentProgram.getListing().getInstructions(func.getBody(), true);
            while (it.hasNext()) {
                Instruction insn = it.next();
                pw.println("INSN " + insn.getAddress() + " " + insn.getMnemonicString()
                        + " " + insn.getLength());
                PcodeOp[] ops = insn.getPcode();
                for (PcodeOp op : ops) {
                    StringBuilder sb = new StringBuilder();
                    sb.append("PCODE ").append(op.getMnemonic()).append(" ");
                    Varnode outVn = op.getOutput();
                    sb.append(outVn == null ? "-" : encode(outVn));
                    for (Varnode in : op.getInputs()) {
                        sb.append(" ").append(encode(in));
                    }
                    pw.println(sb);
                }
            }
        }

        println("P-code exportado: " + args[1]);
    }

    private String encode(Varnode vn) {
        Address a = vn.getAddress();
        if (vn.isRegister()) {
            return "REG:" + currentProgram.getLanguage().getRegister(a, vn.getSize()).getName()
                    + ":" + vn.getSize();
        }
        if (vn.isConstant()) {
            return "CONST:0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize();
        }
        if (vn.isUnique()) {
            return "UNIQUE:0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize();
        }
        if (vn.isAddress()) {
            return "RAM:0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize();
        }
        return "OTHER:" + a.getAddressSpace().getName() + ":0x" + Long.toHexString(vn.getOffset())
                + ":" + vn.getSize();
    }
}
