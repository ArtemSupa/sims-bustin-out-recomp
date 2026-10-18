// Post-script de uso puntual (no forma parte del pipeline principal):
// vuelca N palabras de 4 bytes desde una direccion dada, para inspeccionar
// tablas de punteros directo de la memoria ya importada al proyecto.
//
// Uso: -postScript DumpDwords.java <direccion_hex> <cantidad>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class DumpDwords extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        long base = Long.parseLong(args[0], 16);
        int count = Integer.parseInt(args[1]);

        for (int i = 0; i < count; i++) {
            long addr = base + (long) i * 4;
            Address a = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(addr);
            int val = currentProgram.getMemory().getInt(a);
            println(String.format("0x%08X + 0x%02X = 0x%08X -> 0x%08X", base, i * 4, addr, val));
        }
    }
}
