// Vuelca N medias-palabras (2 bytes) desde una direccion dada, para
// depurar codificacion Thumb bit a bit.
// Uso: -postScript DumpHalfwords.java <direccion_hex> <cantidad>
//@category GBA
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class DumpHalfwords extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        long base = Long.parseLong(args[0], 16);
        int count = Integer.parseInt(args[1]);
        for (int i = 0; i < count; i++) {
            long addr = base + (long) i * 2;
            Address a = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(addr);
            short val = currentProgram.getMemory().getShort(a);
            println(String.format("0x%08X -> 0x%04X", addr, val & 0xFFFF));
        }
    }
}
