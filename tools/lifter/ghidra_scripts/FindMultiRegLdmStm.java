// Script de uso puntual: busca instrucciones LDM/STM con mas de un
// registro en todas las funciones conocidas, para encontrar un caso de
// prueba real para el lifter (push/pop de a un registro ya esta probado,
// falta un ldmia/stmia con una lista larga).
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;

public class FindMultiRegLdmStm extends GhidraScript {

    @Override
    public void run() throws Exception {
        FunctionIterator funcs = currentProgram.getFunctionManager().getFunctions(true);
        int found = 0;
        while (funcs.hasNext() && found < 20) {
            Function func = funcs.next();
            InstructionIterator it = currentProgram.getListing().getInstructions(func.getBody(), true);
            while (it.hasNext()) {
                Instruction insn = it.next();
                String mn = insn.getMnemonicString().toLowerCase();
                if (mn.startsWith("ldm") || mn.startsWith("stm")) {
                    String rep = insn.toString();
                    int commas = rep.length() - rep.replace(",", "").length();
                    if (commas >= 2) {
                        println(func.getEntryPoint() + " " + insn.getAddress() + " " + rep);
                        found++;
                        break;
                    }
                }
            }
        }
        println("Total encontradas: " + found);
    }
}
