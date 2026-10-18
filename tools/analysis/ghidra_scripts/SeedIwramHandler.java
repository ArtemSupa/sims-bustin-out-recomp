// Pre-script de Ghidra headless: siembra como entry point el manejador de
// interrupciones de usuario que la BIOS del GBA despacha, leido de
// IWRAM 0x03007FFC (convencion fija de la BIOS, ver GBATEK). Requiere
// correr DESPUES de ImportIwramSnapshot.java (necesita datos reales en
// IWRAM, no el bloque vacio por defecto).
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;

import java.math.BigInteger;

public class SeedIwramHandler extends GhidraScript {

    private static final long HANDLER_PTR_ADDR = 0x03007FFCL;

    @Override
    public void run() throws Exception {
        Address ptrAddr = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(HANDLER_PTR_ADDR);
        long rawPtr = currentProgram.getMemory().getInt(ptrAddr) & 0xFFFFFFFFL;

        boolean thumb = (rawPtr & 1) != 0;
        long handlerAddr = rawPtr & ~1L;
        Address entry = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(handlerAddr);

        Register tmodeReg = currentProgram.getLanguage().getRegister("TMode");
        if (tmodeReg != null) {
            currentProgram.getProgramContext().setValue(
                tmodeReg, entry, entry, thumb ? BigInteger.ONE : BigInteger.ZERO);
        }

        currentProgram.getSymbolTable().addExternalEntryPoint(entry);
        disassemble(entry);
        createFunction(entry, "_user_irq_handler");

        println(String.format(
            "Handler de IRQ sembrado en 0x%08X (modo %s), leido desde 0x%08X",
            handlerAddr, thumb ? "THUMB" : "ARM", HANDLER_PTR_ADDR));

        // NOTA: _user_irq_handler indexa una tabla de punteros a
        // sub-handlers en IWRAM 0x03001CE4 (ver pseudocodigo decompilado:
        // offsets 0x00, 0x04, 0x08... segun el bit de IE/IF que matchea).
        // Se probo sembrar el slot en offset+0x00 (resolvia a 0x03004290,
        // direccion valida en IWRAM) pero el resultado fueron 12 bytes de
        // "Bad instruction data" -- no es una funcion real, el mapeo
        // offset->tipo de interrupcion que se infirio del pseudocodigo era
        // incorrecto (el orden de chequeo de bits no sigue 0,1,2,3...
        // secuencial). Se descarto en vez de dejar una funcion espuria.
        // Decodificar esa tabla bien requiere leer el desensamblado real,
        // no solo el pseudocodigo -- queda pendiente para una sesion futura.
    }
}
