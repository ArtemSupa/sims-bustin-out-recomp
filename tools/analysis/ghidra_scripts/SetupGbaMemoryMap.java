// Pre-script de Ghidra headless: agrega las regiones de memoria del GBA que
// no vienen en el binario crudo de la ROM (que se importa aparte con
// BinaryLoader en 0x08000000). Mapa de memoria tomado de docs/HARDWARE.md.
//
// Correrlo como -preScript para que las referencias cruzadas del
// auto-analisis se resuelvan contra regiones validas en vez de direcciones
// sin mapear.
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.mem.MemoryConflictException;

public class SetupGbaMemoryMap extends GhidraScript {

    @Override
    public void run() throws Exception {
        addBlock("BIOS", 0x00000000L, 0x4000L, true, false, true, false);
        addBlock("EWRAM", 0x02000000L, 0x40000L, true, true, true, false);
        addBlock("IWRAM", 0x03000000L, 0x8000L, true, true, true, false);
        addBlock("IO", 0x04000000L, 0x400L, true, true, false, true);
        addBlock("PALETTE", 0x05000000L, 0x400L, true, true, false, false);
        addBlock("VRAM", 0x06000000L, 0x18000L, true, true, false, false);
        addBlock("OAM", 0x07000000L, 0x400L, true, true, false, false);
        addBlock("SRAM", 0x0E000000L, 0x10000L, true, true, false, false);

        println("Mapa de memoria del GBA aplicado.");
    }

    private void addBlock(String name, long startOffset, long length,
            boolean read, boolean write, boolean execute, boolean volatileFlag) throws Exception {
        Memory mem = currentProgram.getMemory();
        if (mem.getBlock(name) != null) {
            println("Bloque " + name + " ya existe, se omite.");
            return;
        }
        AddressSpace space = currentProgram.getAddressFactory().getDefaultAddressSpace();
        Address addr = space.getAddress(startOffset);
        try {
            MemoryBlock block = mem.createUninitializedBlock(name, addr, length, false);
            block.setRead(read);
            block.setWrite(write);
            block.setExecute(execute);
            block.setVolatile(volatileFlag);
            println(String.format("Bloque %s creado en 0x%08X, %d bytes.", name, startOffset, length));
        }
        catch (MemoryConflictException e) {
            println("WARN: no se pudo crear el bloque " + name + ": " + e.getMessage());
        }
    }
}
