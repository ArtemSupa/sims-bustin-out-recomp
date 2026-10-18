// Pre-script de Ghidra headless: marca el entry point real de la ROM del
// GBA (0x08000000, siempre en modo ARM al bootear, ver docs/HARDWARE.md) y
// lo desensambla, para que los analizadores de flujo de control real (ARM
// Constant Reference Analyzer, Reference, Subroutine References, Create
// Function) tengan una semilla desde la cual descubrir el resto del codigo
// alcanzable. BinaryLoader (import de binario crudo) no marca puntos de
// entrada por si solo, a diferencia de un loader de ELF/PE.
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;

import java.math.BigInteger;

public class SeedEntryPoint extends GhidraScript {

    private static final long ROM_ENTRY = 0x08000000L;

    @Override
    public void run() throws Exception {
        Address entry = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(ROM_ENTRY);

        Register tmodeReg = currentProgram.getLanguage().getRegister("TMode");
        if (tmodeReg != null) {
            currentProgram.getProgramContext().setValue(tmodeReg, entry, entry, BigInteger.ZERO);
        }

        currentProgram.getSymbolTable().addExternalEntryPoint(entry);

        disassemble(entry);
        createFunction(entry, "_rom_entry");

        println("Entry point sembrado en 0x" + Long.toHexString(ROM_ENTRY));
    }
}
