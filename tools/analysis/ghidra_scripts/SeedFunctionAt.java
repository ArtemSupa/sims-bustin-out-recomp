// Script de uso puntual: crea una funcion en una direccion dada (modo
// Thumb o ARM segun el argumento), para direcciones que Ghidra ya
// desensamblo (siguiendo una referencia resuelta) pero nunca promovio a
// funcion propia -- tipicamente destinos de BRANCHIND cuyo valor resulto
// ser estatico (ej. "adr r0,X; bx r0"), que Create Function no cubre
// porque no es un target de CALL/BL.
//
// Uso: -postScript SeedFunctionAt.java <direccion_hex> <thumb:0|1> [nombre]
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;

import java.math.BigInteger;

public class SeedFunctionAt extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            throw new RuntimeException("Uso: <direccion_hex> <thumb:0|1> [nombre]");
        }
        Address entry = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(args[0]);
        boolean thumb = args[1].equals("1");
        String name = args.length >= 3 ? args[2] : null;

        // Si la direccion ya tiene una instruccion desensamblada (ej.
        // porque el ARM Constant Reference Analyzer ya la siguio), el
        // contexto (modo ARM/Thumb) ya quedo resuelto -- intentar
        // pisarlo de nuevo choca con "Context register change conflicts
        // with one or more instructions". Solo se toca el contexto si
        // todavia no hay nada desensamblado ahi.
        if (currentProgram.getListing().getInstructionAt(entry) == null) {
            Register tmodeReg = currentProgram.getLanguage().getRegister("TMode");
            if (tmodeReg != null) {
                currentProgram.getProgramContext().setValue(
                    tmodeReg, entry, entry, thumb ? BigInteger.ONE : BigInteger.ZERO);
            }
            disassemble(entry);
        }

        currentProgram.getSymbolTable().addExternalEntryPoint(entry);
        createFunction(entry, name);

        println(String.format("Funcion sembrada en 0x%08X (modo %s)%s",
            entry.getOffset(), thumb ? "THUMB" : "ARM",
            name != null ? ": " + name : ""));
    }
}
