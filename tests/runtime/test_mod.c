/* Test del motor de mods (src/runtime/mod.c).
 *
 * Lo que importa verificar, en orden de cuanto duele si se rompe:
 *
 *  1. Que el parche LLEGUE a la ROM y el juego lo lea por el bus. Es todo
 *     el punto de la funcion; si el byte no cambia, no hay mod.
 *  2. Que el aviso de "esto cae sobre codigo" salga cuando corresponde.
 *     Un parche sobre codigo lifteado se aplica sin error y no hace nada:
 *     sin el aviso, el sintoma es "mi mod no funciona" y la causa no es
 *     deducible desde afuera. Es el modo de fallar mas caro que tiene
 *     esta funcion, asi que el aviso es tan parte del contrato como la
 *     escritura.
 *  3. Que un offset fuera de la ROM se RECHACE al cargar, no al aplicar.
 *     Un parche hecho para otra version del juego tiene que dar un error
 *     que se lea al arrancar.
 *  4. Que guardar y volver a leer de el mismo resultado. El menu guarda
 *     al salir; si el ida y vuelta pierde algo, le borra los mods al
 *     usuario sin que nadie se entere.
 *  5. Que un IPS real se lea bien, incluido el RLE y un archivo truncado.
 *     El RLE es la mitad del formato y es facil de implementar al reves.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bus.h"
#include "mod.h"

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

#define CHECK_STR(desc, actual, expected)                                    \
    do {                                                                     \
        if (strcmp((actual), (expected)) != 0) {                             \
            printf("FAIL: %s (obtenido=\"%s\", esperado=\"%s\")\n",          \
                   desc, (actual), (expected));                              \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

/* Un offset de ROM alto y poco interesante: lejos del codigo (que vive en
 * el primer megabyte) y dentro de los 16 MB reales. Se usa para los tests
 * que no deben disparar el aviso de codigo. */
#define DATA_OFF   UINT32_C(0x00F00000)
#define DATA_ADDR  (UINT32_C(0x08000000) + DATA_OFF)

static char g_tmp_dir[512];

static void tmp_path(char *out, size_t n, const char *nombre) {
    snprintf(out, n, "%s%s", g_tmp_dir, nombre);
}

static void write_file(const char *path, const void *data, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        printf("FAIL: no se pudo escribir %s\n", path);
        g_failures++;
        return;
    }
    fwrite(data, 1, n, f);
    fclose(f);
}

static void write_text(const char *path, const char *text) {
    write_file(path, text, strlen(text));
}

/* ------------------------------------------------------------------ */
/* 1. El parche llega a la ROM y se lee por el bus                     */
/* ------------------------------------------------------------------ */
static void test_apply_llega_al_bus(void) {
    mod_reset();
    mod_set_code_ranges(NULL, 0);

    uint8_t antes[4];
    CHECK("bus_rom_read del original", bus_rom_read(DATA_OFF, antes, 4), 1);

    const uint8_t nuevos[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
    int m = mod_add("prueba", 1);
    CHECK("mod_add devuelve el indice 0", m, 0);
    CHECK("mod_add_patch acepta datos", mod_add_patch(m, DATA_ADDR, nuevos, 4), 1);
    CHECK("todavia no se aplico", mod_applied(), 0);
    CHECK("la ROM sigue intacta antes de aplicar",
          mem_read8(DATA_ADDR), antes[0]);

    long escritos = mod_apply_all();
    CHECK("mod_apply_all escribio 4 bytes", escritos, 4);
    CHECK("mod_applied", mod_applied(), 1);

    /* Lo que de verdad importa: el juego lee por mem_read*, no por
     * bus_rom_read. Si esto no cambia, el mod no existe. */
    CHECK("mem_read8 ve el byte parchado", mem_read8(DATA_ADDR), 0xDE);
    CHECK("mem_read32 ve la palabra parchada (little endian)",
          mem_read32(DATA_ADDR), UINT32_C(0xEFBEADDE));

    /* Y la ROM sigue siendo de solo lectura por el camino normal: el
     * motor de mods es la UNICA puerta. Si mem_write8 empezara a escribir
     * la ROM, un bug del juego corromperia datos en silencio. */
    mem_write8(DATA_ADDR, 0x11);
    CHECK("mem_write8 sigue sin poder escribir la ROM",
          mem_read8(DATA_ADDR), 0xDE);

    /* Dejar la ROM como estaba, que el resto de los tests la comparten. */
    bus_rom_write(DATA_OFF, antes, 4);
}

/* El ultimo mod gana cuando dos se pisan, como cualquier gestor de mods. */
static void test_orden_de_aplicacion(void) {
    mod_reset();
    uint8_t antes[2];
    bus_rom_read(DATA_OFF, antes, 2);

    const uint8_t a[2] = { 0x11, 0x11 };
    const uint8_t b[2] = { 0x22, 0x22 };
    int m1 = mod_add("primero", 1);
    mod_add_patch(m1, DATA_ADDR, a, 2);
    int m2 = mod_add("segundo", 1);
    mod_add_patch(m2, DATA_ADDR, b, 2);
    mod_apply_all();
    CHECK("el ultimo mod gana", mem_read8(DATA_ADDR), 0x22);

    /* Un mod apagado no escribe nada. */
    mod_reset();
    bus_rom_write(DATA_OFF, antes, 2);
    int m3 = mod_add("apagado", 0);
    mod_add_patch(m3, DATA_ADDR, a, 2);
    CHECK("un mod apagado no escribe", mod_apply_all(), 0);
    CHECK("la ROM quedo intacta", mem_read8(DATA_ADDR), antes[0]);

    bus_rom_write(DATA_OFF, antes, 2);
}

/* ------------------------------------------------------------------ */
/* 2. El aviso de codigo                                               */
/* ------------------------------------------------------------------ */
static void test_solape_con_codigo(void) {
    mod_reset();
    /* Dos rangos que se SOLAPAN entre si, como los puntos de entrada
     * secundarios reales de symbols/functions.csv. Si el conteo sumara
     * los largos de cada interseccion en vez de la union, aca diria 12
     * en vez de 8 y el aviso mentiria sobre el tamano del problema. */
    static const ModCodeRange ranges[] = {
        { UINT32_C(0x1000), UINT32_C(0x1008) },
        { UINT32_C(0x1004), UINT32_C(0x1008) },
    };
    mod_set_code_ranges(ranges, 2);

    CHECK("todo dentro de codigo",
          mod_code_overlap(UINT32_C(0x1000), 8), 8);
    CHECK("solapes contados una sola vez (union, no suma)",
          mod_code_overlap(UINT32_C(0x1000), 8), 8);
    CHECK("mitad adentro, mitad afuera",
          mod_code_overlap(UINT32_C(0x1004), 8), 4);
    CHECK("enteramente afuera",
          mod_code_overlap(UINT32_C(0x2000), 8), 0);
    CHECK("justo antes del rango",
          mod_code_overlap(UINT32_C(0x0ffc), 4), 0);
    CHECK("justo despues del rango",
          mod_code_overlap(UINT32_C(0x1008), 4), 0);

    /* Sin rangos cargados no se avisa nada (los tests de funciones
     * individuales no linkean la tabla generada). */
    mod_set_code_ranges(NULL, 0);
    CHECK("sin rangos no hay solape",
          mod_code_overlap(UINT32_C(0x1000), 8), 0);
}

/* El aviso de codigo visto desde mod_apply_all(), que es donde el usuario
 * lo recibe. Lo que se verifica: que el parche se aplique IGUAL (puede ser
 * un dato dentro de un rango mal delimitado, y rechazarlo seria peor que
 * avisar) y que el contador diga cuantos bytes no van a servir. */
static void test_aviso_al_aplicar(void) {
    mod_reset();
    static const ModCodeRange ranges[] = {
        { DATA_OFF, DATA_OFF + 2 },   /* los 2 primeros bytes son "codigo" */
    };
    mod_set_code_ranges(ranges, 1);

    /* Se guardan los dos tramos que este test toca, para devolver la ROM
     * como estaba: el buffer se comparte con el resto de los tests. */
    uint8_t antes[0x14];
    bus_rom_read(DATA_OFF, antes, sizeof(antes));

    const uint8_t nuevos[4] = { 0x01, 0x02, 0x03, 0x04 };
    int m = mod_add("pisa codigo", 1);
    mod_add_patch(m, DATA_OFF, nuevos, 4);
    CHECK("se aplico igual, los 4 bytes", mod_apply_all(), 4);
    CHECK("y avisa que 2 de ellos no sirven", mod_last_code_bytes(), 2);
    CHECK("el byte sobre codigo se escribio de todos modos",
          mem_read8(DATA_ADDR), 0x01);

    /* Un mod enteramente sobre datos no dispara nada. */
    mod_reset();
    mod_set_code_ranges(ranges, 1);
    int m2 = mod_add("solo datos", 1);
    mod_add_patch(m2, DATA_OFF + 0x10, nuevos, 4);
    CHECK("se aplico", mod_apply_all(), 4);
    CHECK("sin bytes sobre codigo", mod_last_code_bytes(), 0);

    bus_rom_write(DATA_OFF, antes, sizeof(antes));
    mod_set_code_ranges(NULL, 0);
    mod_reset();
}

/* ------------------------------------------------------------------ */
/* 3. Un offset fuera de la ROM se rechaza AL CARGAR                   */
/* ------------------------------------------------------------------ */
static void test_rechaza_fuera_de_la_rom(void) {
    mod_reset();
    uint32_t rom_size = bus_rom_size();
    CHECK("la ROM esta cargada", rom_size > 0, 1);

    const uint8_t dato[4] = { 1, 2, 3, 4 };
    int m = mod_add("se pasa", 1);
    CHECK("offset mas alla del final: rechazado",
          mod_add_patch(m, rom_size, dato, 4), 0);
    CHECK("el ultimo byte justo adentro: aceptado",
          mod_add_patch(m, rom_size - 4, dato, 4), 1);
    CHECK("cruza el final por un byte: rechazado",
          mod_add_patch(m, rom_size - 3, dato, 4), 0);
    CHECK("largo cero: rechazado",
          mod_add_patch(m, DATA_OFF, dato, 0), 0);
    CHECK("indice de mod invalido: -1",
          mod_add_patch(99, DATA_OFF, dato, 4), -1);
    CHECK("solo entro el parche valido", mod_at(m)->patch_count, 1);
    mod_reset();
}

/* La direccion se acepta como direccion del mapa o como offset crudo: son
 * el mismo lugar, y aceptar una sola seria una trampa de tipeo. */
static void test_direccion_u_offset(void) {
    mod_reset();
    const uint8_t dato[1] = { 0x5A };
    int m = mod_add("las dos formas", 1);
    mod_add_patch(m, DATA_ADDR, dato, 1);   /* 0x08f00000 */
    mod_add_patch(m, DATA_OFF, dato, 1);    /* 0x00f00000 */
    CHECK("los dos parches entraron", mod_at(m)->patch_count, 2);
    CHECK("y apuntan al mismo offset",
          mod_at(m)->patches[0].offset, mod_at(m)->patches[1].offset);
    mod_reset();
}

/* ------------------------------------------------------------------ */
/* 4. Archivo de texto, y el ida y vuelta de guardar/leer              */
/* ------------------------------------------------------------------ */
static void test_archivo_de_texto(void) {
    mod_reset();
    char path[512];
    tmp_path(path, sizeof(path), "mods_test.txt");
    write_text(path,
        "# un comentario\n"
        "; otro comentario\n"
        "\n"
        "[Paleta azul]\n"
        "activo = 1\n"
        "08f00000 = 00 00 1F 7C\n"
        "f00010 = 1F7C\n"
        "\n"
        "[Apagado]\n"
        "activo = 0\n"
        "08f00020 = FF\n"
        "\n"
        "[Con errores]\n"
        "activo = 1\n"
        "nolosoy = 00\n"            /* clave desconocida, no hexadecimal */
        "08f00030 = 0F0\n"          /* cantidad impar de digitos */
        "08f00034 = ZZ\n"           /* no es hexadecimal */
        "08f00038 = AB\n");         /* este si tiene que entrar */

    CHECK("se leyeron 3 mods", mod_load_file(path), 3);
    CHECK("son 3 en la lista", mod_count(), 3);
    CHECK_STR("nombre del primero", mod_at(0)->name, "Paleta azul");
    CHECK("el primero esta activo", mod_at(0)->enabled, 1);
    CHECK("el primero tiene 2 parches", mod_at(0)->patch_count, 2);
    CHECK("6 bytes en total", mod_at(0)->bytes_total, 6);
    CHECK("direccion y offset dan el mismo offset",
          mod_at(0)->patches[0].offset, DATA_OFF);
    CHECK_STR("nombre del segundo", mod_at(1)->name, "Apagado");
    CHECK("el segundo esta apagado", mod_at(1)->enabled, 0);
    /* Las 3 lineas malas se avisan y se saltean; la buena entra. Que el
     * resto del archivo se siga leyendo es el contrato, igual que en los
     * cheats y la configuracion. */
    CHECK("del mod con errores entro solo la linea buena",
          mod_at(2)->patch_count, 1);

    /* Ida y vuelta: guardar y releer tiene que dar la misma lista. */
    char save_path[512];
    tmp_path(save_path, sizeof(save_path), "mods_guardado.txt");
    CHECK("mod_save_file escribio", mod_save_file(save_path), 1);

    mod_reset();
    CHECK("al releer vuelven los 3 mods", mod_load_file(save_path), 3);
    CHECK_STR("el nombre sobrevivio", mod_at(0)->name, "Paleta azul");
    CHECK("los parches sobrevivieron", mod_at(0)->patch_count, 2);
    CHECK("los bytes sobrevivieron", mod_at(0)->bytes_total, 6);
    CHECK("el apagado sigue apagado", mod_at(1)->enabled, 0);
    mod_reset();
}

/* Un .txt de una sola linea, sin encabezado, se acepta: es el caso mas
 * comun al probar algo y pedir ceremonia no ayuda a nadie. */
static void test_texto_sin_encabezado(void) {
    mod_reset();
    char path[512];
    tmp_path(path, sizeof(path), "suelto.txt");
    write_text(path, "08f00000 = 42\n");
    CHECK("se leyo 1 mod", mod_load_file(path), 1);
    CHECK("con 1 parche", mod_at(0)->patch_count, 1);
    mod_reset();
}

/* ------------------------------------------------------------------ */
/* 5. IPS                                                             */
/* ------------------------------------------------------------------ */
static void put_be(uint8_t *p, uint32_t v, int nbytes) {
    for (int i = nbytes - 1; i >= 0; i--) {
        p[nbytes - 1 - i] = (uint8_t)((v >> (8 * i)) & 0xFFu);
    }
}

static size_t build_ips(uint8_t *out) {
    size_t n = 0;
    memcpy(out + n, "PATCH", 5); n += 5;
    /* Trozo literal de 3 bytes en DATA_OFF. */
    put_be(out + n, DATA_OFF, 3); n += 3;
    put_be(out + n, 3, 2);        n += 2;
    out[n++] = 0xAA; out[n++] = 0xBB; out[n++] = 0xCC;
    /* Trozo RLE: 5 veces 0x7E en DATA_OFF+0x10. */
    put_be(out + n, DATA_OFF + 0x10, 3); n += 3;
    put_be(out + n, 0, 2);               n += 2;   /* largo 0 = RLE */
    put_be(out + n, 5, 2);               n += 2;   /* repeticiones */
    out[n++] = 0x7E;
    memcpy(out + n, "EOF", 3); n += 3;
    return n;
}

static void test_ips(void) {
    mod_reset();
    mod_set_code_ranges(NULL, 0);

    uint8_t ips[64];
    size_t n = build_ips(ips);
    char path[512];
    tmp_path(path, sizeof(path), "parche.ips");
    write_file(path, ips, n);

    CHECK("se leyo 1 mod del ips", mod_load_file(path), 1);
    CHECK("2 trozos", mod_at(0)->patch_count, 2);
    CHECK("3 + 5 bytes", mod_at(0)->bytes_total, 8);

    uint8_t antes[0x16];
    bus_rom_read(DATA_OFF, antes, sizeof(antes));
    mod_apply_all();
    CHECK("trozo literal, byte 0", mem_read8(DATA_ADDR + 0), 0xAA);
    CHECK("trozo literal, byte 2", mem_read8(DATA_ADDR + 2), 0xCC);
    /* El RLE: si estuviera implementado al reves (repeticiones y byte
     * cambiados de lugar) esto daria 0x05 cinco veces, o 0x7E una vez. */
    CHECK("RLE, primer byte", mem_read8(DATA_ADDR + 0x10), 0x7E);
    CHECK("RLE, ultimo byte", mem_read8(DATA_ADDR + 0x14), 0x7E);
    CHECK("RLE no se pasa de largo",
          mem_read8(DATA_ADDR + 0x15), antes[0x15]);
    bus_rom_write(DATA_OFF, antes, sizeof(antes));

    /* Un IPS truncado (descarga a medias) avisa y aprovecha lo que pudo
     * leer, no deja la lista en un estado raro. */
    mod_reset();
    char trunc_path[512];
    tmp_path(trunc_path, sizeof(trunc_path), "truncado.ips");
    write_file(trunc_path, ips, n - 6);   /* se come el "EOF" y parte del RLE */
    CHECK("el truncado igual devuelve el mod", mod_load_file(trunc_path), 1);
    CHECK("con el trozo que si estaba completo", mod_at(0)->patch_count, 1);

    /* Un archivo que no es IPS se rechaza por el magic, no se interpreta
     * como texto ni se lee como basura. */
    mod_reset();
    char falso[512];
    tmp_path(falso, sizeof(falso), "nopatch.ips");
    write_text(falso, "esto no es un ips");
    CHECK("un .ips sin \"PATCH\" se rechaza", mod_load_file(falso), -1);
    CHECK("y no deja mods a medias", mod_count(), 0);
    mod_reset();
}

/* Un .txt que referencia un .ips: el mod es uno, los bytes vienen del
 * archivo, y al guardar vuelve a salir como referencia (si saliera como
 * volcado, releerlo aplicaria todo dos veces). */
static void test_txt_que_referencia_ips(void) {
    mod_reset();
    uint8_t ips[64];
    size_t n = build_ips(ips);
    char ips_path[512];
    tmp_path(ips_path, sizeof(ips_path), "referido.ips");
    write_file(ips_path, ips, n);

    char lista[512];
    tmp_path(lista, sizeof(lista), "lista.txt");
    write_text(lista,
        "[Mod grande]\n"
        "activo = 1\n"
        "parche = referido.ips\n"
        "08f00100 = 99\n");

    CHECK("un solo mod, no dos", mod_load_file(lista), 1);
    CHECK("3 parches (2 del ips + 1 inline)", mod_at(0)->patch_count, 3);
    CHECK("el ips se anoto como fuente", mod_at(0)->source_count, 1);
    CHECK_STR("con el nombre tal cual se escribio",
              mod_at(0)->sources[0], "referido.ips");

    char save_path[512];
    tmp_path(save_path, sizeof(save_path), "lista_guardada.txt");
    mod_save_file(save_path);
    mod_reset();
    CHECK("al releer sigue siendo 1 mod", mod_load_file(save_path), 1);
    CHECK("y siguen siendo 3 parches, no 5",
          mod_at(0)->patch_count, 3);
    mod_reset();
}

/* Un archivo que no existe no es un error: es "no hay mods puestos". */
static void test_archivo_inexistente(void) {
    mod_reset();
    char path[512];
    tmp_path(path, sizeof(path), "no_existe_nada.txt");
    remove(path);
    CHECK("no existe -> 0, no -1", mod_load_file(path), 0);
    CHECK("y no hay mods", mod_count(), 0);
}

int main(void) {
    const char *tmp = getenv("TEMP");
    if (!tmp || !tmp[0]) { tmp = getenv("TMPDIR"); }
    if (!tmp || !tmp[0]) { tmp = "."; }
    snprintf(g_tmp_dir, sizeof(g_tmp_dir), "%s/", tmp);

    if (bus_init(ROM_PATH) != 0) {
        printf("FAIL: bus_init no pudo cargar %s\n", ROM_PATH);
        return 1;
    }

    test_apply_llega_al_bus();
    test_orden_de_aplicacion();
    test_solape_con_codigo();
    test_aviso_al_aplicar();
    test_rechaza_fuera_de_la_rom();
    test_direccion_u_offset();
    test_archivo_de_texto();
    test_texto_sin_encabezado();
    test_ips();
    test_txt_que_referencia_ips();
    test_archivo_inexistente();

    mod_reset();
    bus_shutdown();

    if (g_failures == 0) {
        printf("OK: motor de mods (parche a la ROM, aviso de codigo, texto, "
               "IPS, ida y vuelta de guardado)\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
