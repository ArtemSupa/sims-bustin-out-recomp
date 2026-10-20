// Post-script de Ghidra headless: lista los nombres de los userops
// (CALLOTHER) que define el lenguaje ARM:LE:32:v4t -- util para saber
// que userop corresponde a `swi` antes de agregarle traduccion real al
// lifter (en vez de ignorarlo como hace ahora con TODOS los CALLOTHER).
//
// Uso: -postScript ListUserops.java <ruta_salida.txt>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.lang.Language;

import java.io.FileWriter;
import java.io.PrintWriter;

public class ListUserops extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Uso: <ruta_salida>");
        }
        Language lang = currentProgram.getLanguage();
        try (PrintWriter pw = new PrintWriter(new FileWriter(args[0]))) {
            int i = 0;
            while (true) {
                String name = lang.getUserDefinedOpName(i);
                if (name == null) {
                    break;
                }
                pw.println(i + "  " + name);
                i++;
            }
        }
        println("Userops listados en: " + args[0]);
    }
}
