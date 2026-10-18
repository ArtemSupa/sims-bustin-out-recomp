// Script de uso puntual: lista todos los registros (incluyendo
// pseudo-registros de SLEIGH como CY/ZR/NG/OV/mult_addr/TB) que define el
// lenguaje ARM:LE:32:v4t de Ghidra, con su tamano. Sirve para generar
// src/runtime/cpu.h de forma completa en vez de ir agregando campos a
// medida que aparecen en cada funcion.
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.lang.Register;

import java.util.List;

public class ListRegisters extends GhidraScript {

    @Override
    public void run() throws Exception {
        List<Register> regs = currentProgram.getLanguage().getRegisters();
        for (Register r : regs) {
            if (r.isBaseRegister()) {
                println(r.getName() + " size=" + r.getBitLength() / 8);
            }
        }
    }
}
