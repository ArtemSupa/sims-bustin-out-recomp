// Post-script de Ghidra headless: elimina el objeto Function en una
// direccion dada (sin tocar la lista de instrucciones/datos subyacente).
// Uso puntual para cuando una direccion fue identificada por error como
// el INICIO de su propia funcion, cuando en realidad es la COLA de otra
// funcion ya conocida mas larga (ver docs/DECISIONS.md -- caso real:
// FUN_0801f680 sub-contada en 342 bytes dejo su propia cola partida en
// dos "funciones" espurias, FUN_0801f7d6/FUN_0801f828).
//
// Uso: -postScript DeleteFunctionAt.java <direccion_hex>
//@category GBA

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class DeleteFunctionAt extends GhidraScript {

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new RuntimeException("Uso: <direccion_hex>");
        }
        Address entry = currentProgram.getAddressFactory().getAddress(args[0]);
        Function existing = getFunctionAt(entry);
        if (existing == null) {
            println("No hay funcion en " + args[0] + " -- nada que borrar");
            return;
        }
        currentProgram.getFunctionManager().removeFunction(entry);
        println("Funcion borrada en 0x" + entry.toString());
    }
}
