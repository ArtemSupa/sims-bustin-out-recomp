// Post-script de Ghidra headless: decompila UNA sola funcion conocida a
// pseudo-C y la vuelca a un archivo de texto para revision manual (mas
// rapido que ExportDecompiledCode.java cuando solo hace falta auditar
// una funcion puntual). Uso exclusivamente local (el archivo de salida
// nunca se commitea: contiene codigo derivado de la ROM, ver CLAUDE.md
// principio 5).
//
// Uso: -postScript DecompileOne.java <direccion_hex> <ruta_de_salida.c>
//@category GBA

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

import java.io.PrintWriter;
import java.io.FileWriter;

public class DecompileOne extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            throw new RuntimeException("Faltan argumentos: <direccion_hex> <ruta_de_salida.c>");
        }
        Address addr = currentProgram.getAddressFactory().getAddress(args[0]);
        String outPath = args[1];

        Function func = currentProgram.getFunctionManager().getFunctionAt(addr);
        if (func == null) {
            throw new RuntimeException("No hay funcion sembrada en " + addr);
        }

        DecompInterface decomp = new DecompInterface();
        decomp.setOptions(new DecompileOptions());
        decomp.openProgram(currentProgram);

        DecompileResults results = decomp.decompileFunction(func, 60, getMonitor());
        try (PrintWriter pw = new PrintWriter(new FileWriter(outPath))) {
            if (results != null && results.decompileCompleted()) {
                pw.println(results.getDecompiledFunction().getC());
            }
            else {
                pw.println("// decompile failed: " + (results != null ? results.getErrorMessage() : "null result"));
            }
        }
        decomp.dispose();

        println("Decompilada " + func.getName() + " a " + outPath);
    }
}
