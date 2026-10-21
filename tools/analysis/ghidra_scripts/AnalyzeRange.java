// Post-script de uso puntual: corre el auto-analisis COMPLETO de Ghidra
// pero acotado a un RANGO de direcciones (no toda la ROM), para fusionar
// idioms que el disassemble manual (-noanalysis, usado en el resto de
// tools/lifter/) deja sin resolver -- ej. un BL Thumb de 32 bits (dos
// medias-instrucciones de 16 bits) que sin el analizador de constantes
// de Ghidra queda como dos instrucciones separadas en vez de una sola
// llamada real. A diferencia de -import/--overwrite (destructivo, ver
// docs/DECISIONS.md), esto corre sobre el proyecto YA EXISTENTE (-process)
// y solo analiza el rango pedido, nunca el binario entero.
//
// Uso: -postScript AnalyzeRange.java <direccion_inicio_hex> <direccion_fin_hex>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.util.GhidraProgramUtilities;
import ghidra.app.plugin.core.analysis.AutoAnalysisManager;

public class AnalyzeRange extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            throw new RuntimeException("Uso: <direccion_inicio_hex> <direccion_fin_hex>");
        }
        Address start = currentProgram.getAddressFactory().getAddress(args[0]);
        Address end = currentProgram.getAddressFactory().getAddress(args[1]);
        AddressSet set = new AddressSet(start, end);

        AutoAnalysisManager mgr = AutoAnalysisManager.getAnalysisManager(currentProgram);
        mgr.reAnalyzeAll(set);
        mgr.startAnalysis(monitor);

        println("Analisis completo corrido sobre el rango 0x" + args[0] + "-0x" + args[1]);
    }
}
