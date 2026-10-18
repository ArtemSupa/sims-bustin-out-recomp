// Post-script de Ghidra headless: decompila todas las funciones conocidas
// a pseudo-C y las vuelca a un archivo de texto para revision manual. Uso
// exclusivamente local (el archivo de salida nunca se commitea: contiene
// codigo derivado de la ROM, ver CLAUDE.md principio 5).
//
// Uso: -postScript ExportDecompiledCode.java <ruta_de_salida.c>
//@category GBA

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

import java.io.FileWriter;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public class ExportDecompiledCode extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Falta el argumento: ruta del archivo de salida");
        }
        String outPath = args[0];

        DecompInterface decomp = new DecompInterface();
        decomp.setOptions(new DecompileOptions());
        decomp.openProgram(currentProgram);

        List<Function> functions = new ArrayList<>();
        FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
        while (it.hasNext()) {
            functions.add(it.next());
        }
        functions.sort(Comparator.comparing(f -> f.getEntryPoint()));

        try (PrintWriter pw = new PrintWriter(new FileWriter(outPath))) {
            for (Function func : functions) {
                pw.println("==== " + func.getEntryPoint() + " " + func.getName()
                        + " (" + func.getBody().getNumAddresses() + " bytes) ====");
                DecompileResults results = decomp.decompileFunction(func, 30, getMonitor());
                if (results != null && results.decompileCompleted()) {
                    pw.println(results.getDecompiledFunction().getC());
                }
                else {
                    pw.println("// decompile failed: "
                            + (results != null ? results.getErrorMessage() : "null result"));
                }
                pw.println();
            }
        }
        decomp.dispose();

        println("Exportadas " + functions.size() + " funciones decompiladas a " + outPath);
    }
}
