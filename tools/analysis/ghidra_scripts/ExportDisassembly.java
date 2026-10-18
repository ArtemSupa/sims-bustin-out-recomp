// Post-script de Ghidra headless: exporta el desensamblado real (no
// pseudo-C) de una funcion a texto plano, direccion + instruccion por
// linea. Para cuando el pseudocodigo del decompilador simplifica demasiado
// el control de flujo real (ej. tablas de salto, prioridades de bits).
//
// Uso: -postScript ExportDisassembly.java <direccion_hex> <ruta_salida.txt>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

import java.io.FileWriter;
import java.io.PrintWriter;

public class ExportDisassembly extends GhidraScript {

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
                pw.println(insn.getAddress() + "  " + insn);
            }
        }

        println("Desensamblado exportado: " + args[1]);
    }
}
