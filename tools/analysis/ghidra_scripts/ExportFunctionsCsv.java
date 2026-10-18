// Post-script de Ghidra headless: exporta las funciones detectadas por el
// auto-analisis a un CSV (direccion, modo ARM/Thumb, tamano, nombre).
//
// Uso: -postScript ExportFunctionsCsv.java <ruta_del_csv_de_salida>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;
import ghidra.program.model.lang.RegisterValue;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

import java.io.FileWriter;
import java.io.PrintWriter;
import java.math.BigInteger;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public class ExportFunctionsCsv extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Falta el argumento: ruta del CSV de salida");
        }
        String outPath = args[0];

        Register tmodeReg = currentProgram.getLanguage().getRegister("TMode");
        FunctionIterator functions = currentProgram.getFunctionManager().getFunctions(true);

        List<String[]> rows = new ArrayList<>();
        while (functions.hasNext()) {
            Function func = functions.next();
            Address entry = func.getEntryPoint();
            long size = func.getBody().getNumAddresses();

            String mode = "?";
            if (tmodeReg != null) {
                RegisterValue rv = currentProgram.getProgramContext().getRegisterValue(tmodeReg, entry);
                if (rv != null && rv.hasValue()) {
                    BigInteger val = rv.getUnsignedValue();
                    mode = val.equals(BigInteger.ONE) ? "THUMB" : "ARM";
                }
            }

            rows.add(new String[] { entry.toString(), mode, Long.toString(size), func.getName() });
        }

        rows.sort(Comparator.comparing(r -> r[0]));

        try (PrintWriter pw = new PrintWriter(new FileWriter(outPath))) {
            pw.println("address,mode,size_bytes,name");
            for (String[] row : rows) {
                StringBuilder sb = new StringBuilder();
                for (int i = 0; i < row.length; i++) {
                    if (i > 0) {
                        sb.append(",");
                    }
                    sb.append(csvEscape(row[i]));
                }
                pw.println(sb.toString());
            }
        }

        println("Exportadas " + rows.size() + " funciones a " + outPath);
    }

    private String csvEscape(String s) {
        if (s.contains(",") || s.contains("\"") || s.contains("\n")) {
            return "\"" + s.replace("\"", "\"\"") + "\"";
        }
        return s;
    }
}
