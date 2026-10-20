// Post-script de Ghidra headless: busca TODAS las instrucciones `swi`
// (software interrupt, la forma de llamar a la BIOS del GBA) en el
// programa entero, sin depender de limites de Function -- util para
// saber de antemano que numeros de SWI usa el juego de verdad antes de
// decidir que HLE implementar (Fase 4, paso "BIOS (SWI)").
//
// Uso: -postScript FindSwiCalls.java <ruta_salida.txt>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

import java.io.FileWriter;
import java.io.PrintWriter;

public class FindSwiCalls extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Uso: <ruta_salida>");
        }

        FunctionManager fm = currentProgram.getFunctionManager();
        int count = 0;
        try (PrintWriter pw = new PrintWriter(new FileWriter(args[0]))) {
            InstructionIterator it = currentProgram.getListing().getInstructions(true);
            while (it.hasNext()) {
                Instruction insn = it.next();
                String mnem = insn.getMnemonicString().toLowerCase();
                // Ghidra llama "swi"/"swi<cond>" a la instruccion ARM
                // (32 bits) y "svc" a la MISMA instruccion en modo
                // Thumb (16 bits) -- ambas producen el userop
                // "software_interrupt" (15) en el p-code, hay que
                // buscar las dos formas (encontrado real: el primer
                // intento de este script solo buscaba "swi" y se
                // perdio TODAS las svc de Thumb).
                if (mnem.startsWith("swi") || mnem.startsWith("svc")) {
                    Function f = fm.getFunctionContaining(insn.getAddress());
                    String fname = (f == null) ? "(ninguna funcion catalogada)" : f.getName();
                    pw.println(insn.getAddress() + "  " + insn + "  -- en " + fname);
                    count++;
                }
            }
        }
        println("SWI encontradas: " + count + " -- ver " + args[0]);
    }
}
