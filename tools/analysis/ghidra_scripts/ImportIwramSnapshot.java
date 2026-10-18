// Pre-script de Ghidra headless: reemplaza el bloque IWRAM (hasta ahora
// vacio/sin inicializar, ver SetupGbaMemoryMap.java) con una captura real
// de memoria tomada durante una partida real (tools/trace/run_trace.py,
// archivo frameN_iwram.bin). El juego copia parte de su codigo a IWRAM en
// runtime (ej. el manejador de interrupciones, probablemente el driver de
// sonido) -- ese codigo no existe como tal en la ROM estatica, asi que sin
// esto Ghidra nunca puede encontrarlo.
//
// Uso: -preScript ImportIwramSnapshot.java <ruta_al_dump_binario_32768_bytes>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;

import java.io.FileInputStream;
import java.io.InputStream;

public class ImportIwramSnapshot extends GhidraScript {

    private static final long IWRAM_START = 0x03000000L;
    private static final long IWRAM_SIZE = 0x8000L;

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Falta el argumento: ruta del dump binario de IWRAM (32768 bytes)");
        }
        String dumpPath = args[0];

        Memory mem = currentProgram.getMemory();
        MemoryBlock existing = mem.getBlock("IWRAM");
        if (existing != null) {
            mem.removeBlock(existing, monitor);
        }

        AddressSpace space = currentProgram.getAddressFactory().getDefaultAddressSpace();
        Address start = space.getAddress(IWRAM_START);

        try (InputStream in = new FileInputStream(dumpPath)) {
            MemoryBlock block = mem.createInitializedBlock("IWRAM", start, in, IWRAM_SIZE, monitor, false);
            block.setRead(true);
            block.setWrite(true);
            block.setExecute(true);
        }

        println("IWRAM reemplazado con captura real de: " + dumpPath);
    }
}
