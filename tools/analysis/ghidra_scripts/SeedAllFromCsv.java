// Script de recuperacion (2026-10-20, ver docs/DECISIONS.md): re-siembra
// TODAS las funciones listadas en symbols/functions.csv como funciones
// reales de Ghidra (createFunction en la direccion + modo correctos).
// Idempotente -- si una direccion ya tiene una funcion bien delimitada,
// no la toca (misma logica que SeedFunctionAt.java, reusada funcion por
// funcion). Pensado para reconstruir el estado de analisis del proyecto
// despues de un reimport/reanalisis que perdio el sembrado manual
// acumulado de sesiones anteriores -- symbols/functions.csv es la fuente
// de verdad (ya revisada y commiteada), no hace falta re-descubrir nada,
// solo decirle a Ghidra DONDE ya sabemos que hay una funcion.
//
// Uso: -postScript SeedAllFromCsv.java <ruta_functions.csv>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;

import java.io.BufferedReader;
import java.io.FileReader;
import java.math.BigInteger;

public class SeedAllFromCsv extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Uso: <ruta_functions.csv>");
        }
        String csvPath = args[0];

        Register tmodeReg = currentProgram.getLanguage().getRegister("TMode");
        int seeded = 0;
        int skipped = 0;

        try (BufferedReader reader = new BufferedReader(new FileReader(csvPath))) {
            String line = reader.readLine(); // header
            while ((line = reader.readLine()) != null) {
                if (line.isBlank()) continue;
                String[] cols = line.split(",", 4);
                if (cols.length < 4) continue;
                String addrHex = cols[0];
                String mode = cols[1];
                String name = cols[3];
                boolean thumb = mode.equalsIgnoreCase("THUMB");

                Address entry = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(addrHex);

                try {
                    if (currentProgram.getListing().getInstructionAt(entry) == null) {
                        if (tmodeReg != null) {
                            currentProgram.getProgramContext().setValue(
                                tmodeReg, entry, entry, thumb ? BigInteger.ONE : BigInteger.ZERO);
                        }
                        disassemble(entry);
                    }
                    currentProgram.getSymbolTable().addExternalEntryPoint(entry);
                    if (getFunctionAt(entry) == null) {
                        createFunction(entry, name);
                        seeded++;
                    } else {
                        skipped++;
                    }
                } catch (Exception e) {
                    println("ADVERTENCIA: no se pudo sembrar 0x" + addrHex + " (" + name + "): " + e.getMessage());
                }
            }
        }

        println(String.format("SeedAllFromCsv: %d funciones sembradas de nuevo, %d ya existian", seeded, skipped));
    }
}
