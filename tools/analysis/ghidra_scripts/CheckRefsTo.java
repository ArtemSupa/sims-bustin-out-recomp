// Post-script de Ghidra headless, de uso puntual: para cada direccion
// pasada como argumento, imprime quien la referencia (si alguien) y en
// que funcion cae -- para confirmar si una direccion candidata (ej. un
// literal pool real) esta siendo usada por alguna instruccion real.
//
// Uso: -postScript CheckRefsTo.java <ruta_salida.txt> <direccion_hex>...
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.ReferenceManager;

import java.io.FileWriter;
import java.io.PrintWriter;

public class CheckRefsTo extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            throw new RuntimeException("Uso: <ruta_salida> <direccion_hex>...");
        }
        ReferenceManager rm = currentProgram.getReferenceManager();
        try (PrintWriter pw = new PrintWriter(new FileWriter(args[0]))) {
            for (int i = 1; i < args.length; i++) {
                Address addr = currentProgram.getAddressFactory().getAddress(args[i]);
                pw.println("=== " + addr + " ===");
                ReferenceIterator it = rm.getReferencesTo(addr);
                int count = 0;
                while (it.hasNext()) {
                    Reference ref = it.next();
                    Address from = ref.getFromAddress();
                    Function f = currentProgram.getFunctionManager().getFunctionContaining(from);
                    String fname = (f == null) ? "(ninguna funcion)" : f.getName();
                    pw.println("  ref desde " + from + " (" + fname + "), tipo=" + ref.getReferenceType());
                    count++;
                }
                pw.println("  total refs: " + count);
            }
        }
        println("Listo: " + args[0]);
    }
}
