// Post-script de Ghidra headless: desensambla un RANGO CRUDO de
// direcciones (no atado a los limites de ninguna funcion ya definida),
// direccion + instruccion por linea. Para investigar clusters de
// "limites mal puestos" donde el limite de funcion real no coincide
// con lo que Ghidra detecto automaticamente.
//
// Uso: -postScript ExportRawRange.java <direccion_inicio_hex> <direccion_fin_hex> <ruta_salida.txt>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

import java.io.FileWriter;
import java.io.PrintWriter;

public class ExportRawRange extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 3) {
            throw new RuntimeException("Uso: <inicio_hex> <fin_hex> <ruta_salida>");
        }
        Address start = currentProgram.getAddressFactory().getAddress(args[0]);
        Address end = currentProgram.getAddressFactory().getAddress(args[1]);
        AddressSet set = new AddressSet(start, end);

        try (PrintWriter pw = new PrintWriter(new FileWriter(args[2]))) {
            InstructionIterator it = currentProgram.getListing().getInstructions(set, true);
            while (it.hasNext()) {
                Instruction insn = it.next();
                pw.println(insn.getAddress() + "  " + insn);
            }
        }

        println("Rango crudo exportado: " + args[2]);
    }
}
