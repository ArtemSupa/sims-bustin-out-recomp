// Como SeedFunctionAt.java, pero para cuando la direccion YA fue
// desensamblada con el modo EQUIVOCADO (ej. se asumio THUMB por
// convencion de la zona, pero esta direccion puntual resulto ser ARM)
// -- a diferencia de SeedFunctionAt.java, esta SIEMPRE limpia el
// listado (instrucciones + funcion) en el rango dado antes de fijar el
// contexto correcto y volver a desensamblar, en vez de saltearse el
// paso si ya hay algo ahi.
//
// Uso: -postScript ReseedFunctionAt.java <direccion_hex> <thumb:0|1>
//      <bytes_a_limpiar> [nombre]
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;

import java.math.BigInteger;

public class ReseedFunctionAt extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 3) {
            throw new RuntimeException("Uso: <direccion_hex> <thumb:0|1> <bytes_a_limpiar> [nombre]");
        }
        Address entry = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(args[0]);
        boolean thumb = args[1].equals("1");
        long clearLen = Long.parseLong(args[2]);
        String name = args.length >= 4 ? args[3] : null;
        Address end = entry.add(clearLen - 1);

        Function existing = getFunctionAt(entry);
        if (existing != null) {
            currentProgram.getFunctionManager().removeFunction(entry);
        }
        clearListing(entry, end);

        Register tmodeReg = currentProgram.getLanguage().getRegister("TMode");
        if (tmodeReg != null) {
            currentProgram.getProgramContext().setValue(
                tmodeReg, entry, entry, thumb ? BigInteger.ONE : BigInteger.ZERO);
        }
        disassemble(entry);
        currentProgram.getSymbolTable().addExternalEntryPoint(entry);
        createFunction(entry, name);

        println(String.format("Funcion RE-sembrada en 0x%08X (modo %s)%s",
            entry.getOffset(), thumb ? "THUMB" : "ARM",
            name != null ? ": " + name : ""));
    }
}
