// Pre-script de Ghidra headless: desactiva los analizadores que buscan
// inicios de funcion por patrones de bytes en TODO el binario (en vez de
// seguir flujo de control real desde el entry point). Sin esto, Ghidra
// interpreta graficos, audio y datos de nivel de la ROM como codigo y
// genera decenas de miles de "funciones" espurias (cuerpos de 1-3 bytes,
// tamanios imposibles en Thumb real, que mide 2 bytes por instruccion).
//
// Se mantienen los analizadores que siguen flujo de control real
// (ARM Constant Reference Analyzer, Reference, Subroutine References,
// Create Function activado por esas referencias), que son los que
// realmente importan para encontrar codigo alcanzable.
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.framework.options.Options;
import ghidra.program.model.listing.Program;

public class DisableAggressiveFunctionSearch extends GhidraScript {

    private static final String[] ANALYZERS_TO_DISABLE = {
        "Function Start Search",
        "Function Start Search After Code",
        "Function Start Search After Data",
        "Function Start Pre Search",
        "Function Start Search delayed - One Time",
        "Create Address Tables",
        "Create Address Tables - One Time",
        "Non-Returning Functions - Discovered",
    };

    @Override
    public void run() throws Exception {
        Options options = currentProgram.getOptions(Program.ANALYSIS_PROPERTIES);
        for (String name : ANALYZERS_TO_DISABLE) {
            if (options.contains(name)) {
                options.setBoolean(name, false);
                println("Analizador desactivado: " + name);
            }
            else {
                println("WARN: no se encontro la opcion de analizador: " + name);
            }
        }
    }
}
