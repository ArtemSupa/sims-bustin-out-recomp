// Script de uso puntual: reporta si una direccion tiene una funcion
// definida (y cual), si ya esta desensamblada, y si hay datos definidos
// ahi.
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.Data;

public class CheckAddress extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Address addr = currentProgram.getAddressFactory().getAddress(args[0]);

        Function func = currentProgram.getFunctionManager().getFunctionContaining(addr);
        println("Funcion que contiene " + addr + ": " + (func == null ? "NINGUNA" : func.getName() + " @ " + func.getEntryPoint()));

        Instruction insn = currentProgram.getListing().getInstructionAt(addr);
        println("Instruccion ya desensamblada ahi: " + (insn == null ? "NO" : insn.toString()));

        Data data = currentProgram.getListing().getDataAt(addr);
        println("Dato definido ahi: " + (data == null ? "NO" : data.toString()));
    }
}
