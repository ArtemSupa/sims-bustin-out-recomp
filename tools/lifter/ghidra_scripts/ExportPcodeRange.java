// Post-script de Ghidra headless: exporta el P-code de un RANGO CRUDO de
// direcciones (no atado a los limites de ningun objeto Function de
// Ghidra), igual que ExportRawRange.java hace para desensamblado. Mismo
// formato de salida que ExportPcode.java (ver ese archivo para el
// detalle de la codificacion de varnodes).
//
// Existe porque algunas rutinas reales de la ROM tienen multiples puntos
// de entrada con una "cola" de instrucciones compartida que SE SOLAPA
// con el cuerpo de otra funcion ya correctamente delimitada -- Ghidra
// rechaza representar eso como un solo Function.setBody() ancho
// (OverlappingFunctionException, confirmado empiricamente). Pedir el
// p-code por AddressSet en vez de por Function evita el problema: nunca
// se crea ni se modifica ningun objeto Function, solo se listan
// instrucciones ya desensambladas en un rango. Ver docs/DECISIONS.md
// (2026-10-19) para el caso real que motivo esto.
//
// Uso: -postScript ExportPcodeRange.java <direccion_inicio_hex> <direccion_fin_hex> <ruta_salida.txt>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.pcode.PcodeOp;
import ghidra.program.model.pcode.Varnode;

import java.io.FileWriter;
import java.io.PrintWriter;

public class ExportPcodeRange extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 3) {
            throw new RuntimeException("Uso: <direccion_inicio_hex> <direccion_fin_hex> <ruta_salida>");
        }
        Address start = currentProgram.getAddressFactory().getAddress(args[0]);
        Address end = currentProgram.getAddressFactory().getAddress(args[1]);
        AddressSet set = new AddressSet(start, end);

        try (PrintWriter pw = new PrintWriter(new FileWriter(args[2]))) {
            InstructionIterator it = currentProgram.getListing().getInstructions(set, true);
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
        }

        println("P-code de rango exportado: " + args[2]);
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
