/* Test del motor de cheats (src/runtime/cheat.c).
 *
 * Lo que importa verificar, en orden de cuanto duele si se rompe:
 *
 *  1. Que las escrituras se apliquen DE VERDAD sobre el bus, y en el ancho
 *     correcto. Un cheat de 8 bits que escriba 32 pisa tres bytes del
 *     vecino, y el sintoma seria un juego corrupto sin relacion aparente
 *     con el cheat.
 *  2. Que se apliquen CADA VEZ, no una sola. El juego recalcula sus
 *     variables; un cheat que escribe una vez no sirve para nada.
 *  3. Que una direccion que NO es RAM se rechace al cargar. Una direccion
 *     mal tipeada que caiga en los registros de I/O puede disparar un DMA
 *     o reprogramar un timer, y eso se investiga como si fuera un bug del
 *     emulador.
 *  4. Que un archivo editado a mano con errores no tire el resto.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"
#include "cheat.h"

#ifndef ROM_PATH
#define ROM_PATH "rom/baserom.gba"
#endif

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        unsigned long long a_ = (unsigned long long)(actual);                \
        unsigned long long e_ = (unsigned long long)(expected);              \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%llX, esperado=0x%llX)\n",          \
                   desc, a_, e_);                                            \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

static const char *PATH = "test_cheats_tmp.txt";

static void write_file(const char *contents) {
    FILE *f = fopen(PATH, "w");
    if (!f) { printf("FAIL: no se pudo crear %s\n", PATH); g_failures++; return; }
    fputs(contents, f);
    fclose(f);
}

int main(void) {
    check_true("bus_init carga la ROM", bus_init(ROM_PATH) == 0);

    const uint32_t EW = 0x02003000u;  /* EWRAM, lejos del buffer de audio */

    /* --- Lo basico: se aplica, en el ancho correcto. --- */
    {
        cheat_reset();
        CHECK("lista vacia", cheat_count(), 0);

        int i = cheat_add("Dinero", 1);
        check_true("se agrega el cheat", i == 0);
        CHECK("hay uno", cheat_count(), 1);
        check_true("se puede consultar", cheat_at(0) != NULL);
        check_true("se guardo el nombre", strcmp(cheat_at(0)->name, "Dinero") == 0);

        CHECK("se agrega la escritura", cheat_add_poke(i, EW, 0x12345678u, 32), 1);

        mem_write32(EW, 0);
        cheat_apply();
        CHECK("escribe 32 bits", mem_read32(EW), 0x12345678u);
    }

    /* --- El ancho importa: un poke de 8 bits NO puede pisar a los vecinos. --- */
    {
        cheat_reset();
        int i = cheat_add("Un byte", 1);
        cheat_add_poke(i, EW, 0xAAu, 8);

        mem_write32(EW, 0x11223344u);
        cheat_apply();
        CHECK("el byte cambio", mem_read8(EW), 0xAAu);
        CHECK("y los otros tres NO se tocaron",
              mem_read32(EW) & 0xFFFFFF00u, 0x11223300u);
    }
    {
        cheat_reset();
        int i = cheat_add("Media palabra", 1);
        cheat_add_poke(i, EW, 0xBEEFu, 16);

        mem_write32(EW, 0x11223344u);
        cheat_apply();
        CHECK("los 16 bits bajos cambiaron", mem_read16(EW), 0xBEEFu);
        CHECK("y los altos no", mem_read16(EW + 2u), 0x1122u);
    }

    /* --- SE APLICA CADA VEZ. Esto es el corazon del asunto: el juego pisa
     * sus variables constantemente, asi que un cheat que escribe una sola
     * vez no sirve de nada. --- */
    {
        cheat_reset();
        int i = cheat_add("Persistente", 1);
        cheat_add_poke(i, EW, 999u, 32);

        for (int frame = 0; frame < 5; frame++) {
            cheat_apply();
            CHECK("tras aplicar, el valor esta", mem_read32(EW), 999u);
            /* El "juego" lo pisa, como hace de verdad. */
            mem_write32(EW, 0);
        }
        cheat_apply();
        CHECK("y el ultimo tambien gana", mem_read32(EW), 999u);
    }

    /* --- Prender y apagar. --- */
    {
        cheat_reset();
        int i = cheat_add("Apagable", 0);
        cheat_add_poke(i, EW, 0x55u, 8);

        mem_write8(EW, 0);
        cheat_apply();
        CHECK("apagado: no escribe", mem_read8(EW), 0);

        CHECK("se puede prender", cheat_set_enabled(i, 1), 1);
        cheat_apply();
        CHECK("prendido: escribe", mem_read8(EW), 0x55u);

        cheat_set_enabled(i, 0);
        mem_write8(EW, 0);
        cheat_apply();
        CHECK("apagado de nuevo: no escribe", mem_read8(EW), 0);

        CHECK("indice invalido no rompe", cheat_set_enabled(99, 1), 0);
        check_true("ni consultarlo", cheat_at(99) == NULL && cheat_at(-1) == NULL);
    }

    /* --- Direcciones que NO son RAM escribible se rechazan. Esta es la
     * proteccion que evita que un typo se investigue como bug del
     * emulador. --- */
    {
        cheat_reset();
        int i = cheat_add("Peligroso", 1);
        CHECK("la ROM se rechaza",        cheat_add_poke(i, 0x08000000u, 1, 32), 0);
        CHECK("los registros de I/O tambien", cheat_add_poke(i, 0x04000000u, 1, 16), 0);
        CHECK("DMA0CNT, el caso feo",     cheat_add_poke(i, 0x040000BAu, 1, 16), 0);
        CHECK("la BIOS tambien",          cheat_add_poke(i, 0x00000000u, 1, 32), 0);
        CHECK("y una direccion de nadie", cheat_add_poke(i, 0x01000000u, 1, 32), 0);
        CHECK("ninguna entro",            cheat_at(i)->poke_count, 0);

        CHECK("EWRAM si",  cheat_add_poke(i, 0x02000000u, 1, 32), 1);
        CHECK("IWRAM si",  cheat_add_poke(i, 0x03000000u, 1, 32), 1);
        CHECK("paleta si", cheat_add_poke(i, 0x05000000u, 1, 16), 1);
        CHECK("VRAM si",   cheat_add_poke(i, 0x06000000u, 1, 16), 1);
        CHECK("OAM si",    cheat_add_poke(i, 0x07000000u, 1, 16), 1);

        /* Un ancho que no existe tampoco. */
        CHECK("ancho de 12 bits no existe", cheat_add_poke(i, EW, 1, 12), 0);
    }

    /* --- Round-trip por archivo. --- */
    {
        cheat_reset();
        int a = cheat_add("Dinero al maximo", 1);
        cheat_add_poke(a, 0x02001234u, 999999u, 32);
        cheat_add_poke(a, 0x02001238u, 7u, 8);
        int b = cheat_add("Otro apagado", 0);
        cheat_add_poke(b, 0x03000100u, 0xABCDu, 16);

        CHECK("se escribe", cheat_save_file(PATH), 1);

        cheat_reset();
        CHECK("lista vacia tras reset", cheat_count(), 0);
        CHECK("se leen los dos", cheat_load_file(PATH), 2);
        CHECK("quedaron dos", cheat_count(), 2);
        check_true("nombre del primero",
                   strcmp(cheat_at(0)->name, "Dinero al maximo") == 0);
        CHECK("el primero estaba activo", cheat_at(0)->enabled, 1);
        CHECK("y tiene sus dos escrituras", cheat_at(0)->poke_count, 2);
        CHECK("direccion", cheat_at(0)->pokes[0].address, 0x02001234u);
        CHECK("valor",     cheat_at(0)->pokes[0].value, 999999u);
        CHECK("ancho",     cheat_at(0)->pokes[0].width, 32);
        CHECK("ancho del segundo poke", cheat_at(0)->pokes[1].width, 8);
        CHECK("el segundo cheat estaba apagado", cheat_at(1)->enabled, 0);
        check_true("nombre del segundo",
                   strcmp(cheat_at(1)->name, "Otro apagado") == 0);
    }

    /* --- Archivo que no existe: no es error. --- */
    {
        remove(PATH);
        cheat_reset();
        CHECK("sin archivo: 0, no error", cheat_load_file(PATH), 0);
        CHECK("y nada cargado", cheat_count(), 0);
    }

    /* --- Tolerancia a un archivo escrito a mano. La clave buena del FINAL
     * tiene que leerse igual: ningun error puede cortar la lectura. --- */
    {
        write_file(
            "# comentario\n"
            "; otro\n"
            "02009999:32 = 1\n"                 /* dato antes del primer [nombre] */
            "[Primero]\n"
            "activo = 1\n"
            "   0x02002000 : 16   =   0x1234   \n"  /* espacios por todos lados */
            "02002004 = 7\n"                    /* sin ancho: 32 por defecto */
            "[Sin cerrar\n"                     /* falta el ] */
            "02002008:16 = 5\n"                 /* sigue siendo del Primero */
            "[Segundo]\n"
            "activo = quizas\n"                 /* no es numero */
            "0x08000000:32 = 1\n"               /* ROM: se rechaza */
            "0x04000000:16 = 1\n"               /* I/O: se rechaza */
            "02002010:12 = 1\n"                 /* ancho invalido */
            "lalala\n"                          /* basura */
            "nodireccion:32 = 1\n"              /* izquierda no numerica */
            "0x0200201C:8 = novalor\n"          /* derecha no numerica */
            "0x02002020:8 = 42\n");             /* esta SI tiene que entrar */

        cheat_reset();
        int n = cheat_load_file(PATH);
        CHECK("se leyeron los dos bloques", n, 2);
        CHECK("el primero junto sus tres escrituras", cheat_at(0)->poke_count, 3);
        CHECK("los espacios no estorban", cheat_at(0)->pokes[0].address, 0x02002000u);
        CHECK("valor en hexa", cheat_at(0)->pokes[0].value, 0x1234u);
        CHECK("sin ancho explicito: 32", cheat_at(0)->pokes[1].width, 32);
        CHECK("el segundo rechazo todo lo malo...", cheat_at(1)->poke_count, 1);
        CHECK("...y acepto la ultima linea buena",
              cheat_at(1)->pokes[0].address, 0x02002020u);
        CHECK("con su valor", cheat_at(1)->pokes[0].value, 42u);
        CHECK("y \"activo\" invalido lo deja apagado", cheat_at(1)->enabled, 0);
    }

    /* --- Codigos GameShark pegados tal cual. El usuario los va a sacar de
     * internet en ese formato, no traducidos a mano. --- */
    {
        CheatPoke pk;

        /* El codigo REAL que paso el usuario para este juego:
         * "Dinero ilimitado (GameShark): 13003954 0000FFFF".
         * Tipo 1 = 16 bits, direccion 0x03003954 (IWRAM), valor 0xFFFF. */
        CHECK("el codigo real del usuario se interpreta",
              cheat_parse_gameshark(0x13003954u, 0x0000FFFFu, &pk), 1);
        CHECK("  direccion", pk.address, 0x03003954u);
        CHECK("  valor",     pk.value,   0xFFFFu);
        CHECK("  ancho",     pk.width,   16);

        /* Los otros dos tipos de escritura directa. */
        CHECK("tipo 0 = 8 bits",
              cheat_parse_gameshark(0x02003000u, 0x000000ABu, &pk), 1);
        CHECK("  ancho 8", pk.width, 8);
        CHECK("  y solo el byte bajo del valor", pk.value, 0xABu);

        CHECK("tipo 2 = 32 bits",
              cheat_parse_gameshark(0x22003000u, 0x12345678u, &pk), 1);
        CHECK("  ancho 32", pk.width, 32);
        CHECK("  valor entero", pk.value, 0x12345678u);

        /* Un tipo que no es de escritura directa (condicionales, slides)
         * necesitaria un interprete de codigos entero: se rechaza en vez
         * de escribir cualquier cosa. */
        CHECK("un tipo no soportado se rechaza",
              cheat_parse_gameshark(0x82003000u, 1u, &pk), 0);

        /* Un codigo CIFRADO se reconoce porque su direccion no es RAM.
         * Rechazarlo es lo correcto: aplicarlo escribiria al azar. */
        CHECK("un codigo cifrado (direccion que no es RAM) se rechaza",
              cheat_parse_gameshark(0x1A3F7C21u, 0xDEADBEEFu, &pk), 0);
    }

    /* --- Y pegados en el archivo, mezclados con el formato propio. --- */
    {
        write_file(
            "[Dinero ilimitado]\n"
            "activo = 1\n"
            "13003954 0000FFFF\n"
            "\n"
            "[Mezclado]\n"
            "activo = 1\n"
            "02003000:8 = 5\n"          /* formato propio */
            "22003004 000003E7\n"       /* GameShark, 32 bits */
            "1A3F7C21 DEADBEEF\n"       /* cifrado: se rechaza */
            "0200300A:16 = 9\n");       /* y esta ultima tiene que entrar */

        cheat_reset();
        CHECK("se leen los dos", cheat_load_file(PATH), 2);

        CHECK("el codigo del usuario entro", cheat_at(0)->poke_count, 1);
        CHECK("  direccion", cheat_at(0)->pokes[0].address, 0x03003954u);
        CHECK("  valor",     cheat_at(0)->pokes[0].value, 0xFFFFu);
        CHECK("  ancho",     cheat_at(0)->pokes[0].width, 16);
        CHECK("y quedo activo", cheat_at(0)->enabled, 1);

        CHECK("el mezclado tomo las tres buenas y rechazo la cifrada",
              cheat_at(1)->poke_count, 3);
        CHECK("  la propia",      cheat_at(1)->pokes[0].address, 0x02003000u);
        CHECK("  el GameShark",   cheat_at(1)->pokes[1].address, 0x02003004u);
        CHECK("  con su valor",   cheat_at(1)->pokes[1].value, 999u);
        CHECK("  y la ultima, o sea que nada corto la lectura",
              cheat_at(1)->pokes[2].address, 0x0200300Au);

        /* Y de verdad escribe lo que dice el codigo. */
        mem_write16(0x03003954u, 0);
        cheat_apply();
        CHECK("el cheat del usuario escribe 0xFFFF en 0x03003954",
              mem_read16(0x03003954u), 0xFFFFu);
    }

    /* --- Cargar NO vacia la lista: se puede apilar mas de un archivo. --- */
    {
        write_file("[Uno]\nactivo = 1\n0x02002000:8 = 1\n");
        cheat_reset();
        cheat_load_file(PATH);
        CHECK("primero uno", cheat_count(), 1);
        write_file("[Dos]\nactivo = 1\n0x02002001:8 = 2\n");
        cheat_load_file(PATH);
        CHECK("ahora dos: cargar apila, no reemplaza", cheat_count(), 2);
    }

    remove(PATH);
    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: motor de cheats -- escrituras reales sobre el bus en 8, 16 "
               "y 32 bits sin pisar vecinos, aplicadas en CADA frame (que es "
               "lo que las hace servir), prendido/apagado, rechazo de la ROM "
               "y de los registros de I/O, round-trip por archivo, y "
               "codigos GameShark pegados tal cual (con los cifrados "
               "rechazados por su direccion), y tolerancia a un archivo "
               "editado a mano sin que un error corte la lectura del resto\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
