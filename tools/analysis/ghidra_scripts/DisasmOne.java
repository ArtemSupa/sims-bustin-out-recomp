// Script de uso puntual: desensambla UNA instruccion en una direccion
// dada (sin crear funcion, sin tocar nada mas) y muestra su mnemonico,
// longitud, y flujos (destinos de salto reales calculados por Ghidra)
// -- para verificar a mano un branch/target sin depender de decodificar
// bits manualmente.
// Uso: -postScript DisasmOne.java <direccion_hex> <thumb:0|1>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Instruction;

import java.math.BigInteger;

public class DisasmOne extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Address addr = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(args[0]);
        boolean thumb = args.length < 2 || args[1].equals("1");

        if (currentProgram.getListing().getInstructionAt(addr) == null) {
            Register tmodeReg = currentProgram.getLanguage().getRegister("TMode");
            if (tmodeReg != null) {
                currentProgram.getProgramContext().setValue(
                    tmodeReg, addr, addr, thumb ? BigInteger.ONE : BigInteger.ZERO);
            }
        }
        Instruction insn = disassemble(addr) ? currentProgram.getListing().getInstructionAt(addr) : currentProgram.getListing().getInstructionAt(addr);
        if (insn == null) {
            println("NO SE PUDO DESENSAMBLAR en " + addr);
            return;
        }
        println("INSN " + insn.getAddress() + ": " + insn + " (len=" + insn.getLength() + ")");
        for (Address flow : insn.getFlows()) {
            println("  FLOW -> " + flow);
        }
    }
}
