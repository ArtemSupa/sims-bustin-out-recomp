// Post-script de Ghidra headless: exporta el P-code de TODAS las
// funciones conocidas del programa a un solo archivo de texto, separadas
// por marcadores "FUNCTION <direccion>". Mucho mas eficiente que invocar
// Ghidra headless una vez por funcion (el arranque de la JVM domina el
// tiempo de cada invocacion individual).
//
// Mismo formato de instrucciones/p-code que ExportPcode.java (ver ese
// archivo para el detalle de la codificacion de varnodes), con el agregado
// de la linea "FUNCTION <direccion>" al principio de cada funcion.
//
// Uso: -postScript ExportAllPcode.java <ruta_salida.txt>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.pcode.PcodeOp;
import ghidra.program.model.pcode.Varnode;

import java.io.FileWriter;
import java.io.PrintWriter;

public class ExportAllPcode extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Uso: <ruta_salida>");
        }

        int count = 0;
        try (PrintWriter pw = new PrintWriter(new FileWriter(args[0]))) {
            FunctionIterator funcs = currentProgram.getFunctionManager().getFunctions(true);
            while (funcs.hasNext()) {
                Function func = funcs.next();
                pw.println("FUNCTION " + func.getEntryPoint());

                InstructionIterator it = currentProgram.getListing().getInstructions(func.getBody(), true);
                while (it.hasNext()) {
                    Instruction insn = it.next();
                    pw.println("INSN " + insn.getAddress() + " " + insn.getMnemonicString()
                            + " " + insn.getLength());
                    PcodeOp[] ops = insn.getPcode();
                    for (PcodeOp op : ops) {
                        StringBuilder sb = new StringBuilder();
                        sb.append("PCODE ").append(op.getMnemonic()).append(" ");
                        Varnode outVn = op.getOutput();
                        sb.append(outVn == null ? "-" : encode(outVn));
                        for (Varnode in : op.getInputs()) {
                            sb.append(" ").append(encode(in));
                        }
                        pw.println(sb);
                    }
                }
                count++;
            }
        }

        println("P-code de " + count + " funciones exportado a: " + args[0]);
    }

    private String encode(Varnode vn) {
        Address a = vn.getAddress();
        if (vn.isRegister()) {
            return "REG:" + currentProgram.getLanguage().getRegister(a, vn.getSize()).getName()
                    + ":" + vn.getSize();
        }
        if (vn.isConstant()) {
            return "CONST:0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize();
        }
        if (vn.isUnique()) {
            return "UNIQUE:0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize();
        }
        if (vn.isAddress()) {
            return "RAM:0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize();
        }
        return "OTHER:" + a.getAddressSpace().getName() + ":0x" + Long.toHexString(vn.getOffset())
                + ":" + vn.getSize();
    }
}
