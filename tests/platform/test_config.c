/* Test de la configuracion persistida (src/platform/config.c).
 *
 * Por que existe: un archivo de configuracion lo edita una persona, y una
 * persona se equivoca. El criterio es que un typo nunca tire la
 * configuracion entera -- la clave mala se ignora y el resto se lee -- y
 * eso es precisamente la clase de cosa que se rompe sin que nadie se
 * entere hasta que un usuario pierde su mapeo de botones.
 *
 * Esta aparte de sdl_platform.c y sin dependencia de SDL justamente para
 * poder probarse: las teclas se guardan por NOMBRE y la traduccion a
 * codigos la hace la capa de SDL.
 */
#include <stdio.h>
#include <string.h>

#include "config.h"

static int g_failures = 0;

#define CHECK_INT(desc, actual, expected)                                    \
    do {                                                                     \
        long a_ = (long)(actual);                                            \
        long e_ = (long)(expected);                                          \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=%ld, esperado=%ld)\n", desc, a_, e_); \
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

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

static const char *PATH = "test_config_tmp.ini";

static void write_file(const char *contents) {
    FILE *f = fopen(PATH, "w");
    if (!f) { printf("FAIL: no se pudo crear %s\n", PATH); g_failures++; return; }
    fputs(contents, f);
    fclose(f);
}

int main(void) {
    /* --- Valores por defecto: son los que el juego venia usando. --- */
    {
        Config c;
        config_defaults(&c);
        CHECK_STR("por defecto: A es Z", c.keys[CFG_BTN_A], "Z");
        CHECK_STR("por defecto: Start es Return", c.keys[CFG_BTN_START], "Return");
        CHECK_INT("por defecto: escala 3", c.scale, 3);
        CHECK_INT("por defecto: audio prendido", c.audio_enabled, 1);
        CHECK_INT("por defecto: colchon 60 ms", c.audio_latency_ms, 60);
        CHECK_INT("por defecto: volumen 100", c.audio_volume, 100);
        check_true("hay etiqueta para cada boton", config_button_label(0) != NULL &&
                   config_button_label(CFG_BUTTON_COUNT - 1) != NULL);
        check_true("fuera de rango no devuelve etiqueta",
                   config_button_label(CFG_BUTTON_COUNT) == NULL &&
                   config_button_label(-1) == NULL);
    }

    /* --- Sin archivo: no es un error, es la primera vez. --- */
    {
        remove(PATH);
        Config c;
        config_defaults(&c);
        CHECK_INT("sin archivo: no es error", config_load(&c, PATH), 0);
        CHECK_INT("sin archivo: los valores por defecto quedan", c.scale, 3);
    }

    /* --- Round-trip: lo que se escribe es lo que se vuelve a leer. --- */
    {
        Config a;
        config_defaults(&a);
        snprintf(a.keys[CFG_BTN_A], CFG_KEYNAME_MAX, "Space");
        snprintf(a.keys[CFG_BTN_START], CFG_KEYNAME_MAX, "Left Shift");
        a.scale = 5;
        a.audio_enabled = 0;
        a.audio_latency_ms = 120;
        a.audio_volume = 42;
        CHECK_INT("se escribe el archivo", config_save(&a, PATH), 1);

        Config b;
        config_defaults(&b);
        CHECK_INT("se lee el archivo", config_load(&b, PATH), 1);
        CHECK_STR("round-trip: A", b.keys[CFG_BTN_A], "Space");
        CHECK_STR("round-trip: un nombre con espacios sobrevive",
                  b.keys[CFG_BTN_START], "Left Shift");
        CHECK_INT("round-trip: escala", b.scale, 5);
        CHECK_INT("round-trip: audio", b.audio_enabled, 0);
        CHECK_INT("round-trip: colchon", b.audio_latency_ms, 120);
        CHECK_INT("round-trip: volumen", b.audio_volume, 42);
        /* Y los botones que no se tocaron siguen en su valor. */
        CHECK_STR("round-trip: lo no modificado sigue igual",
                  b.keys[CFG_BTN_B], "X");
    }

    /* --- Tolerancia a un archivo editado a mano con errores. Lo que
     * importa: la clave buena de la ULTIMA linea se lee igual, o sea que
     * ningun error corto la lectura. --- */
    {
        write_file(
            "# un comentario\n"
            "; otro estilo de comentario\n"
            "\n"
            "   boton_a   =   Q   \n"            /* espacios de sobra */
            "esta_clave_no_existe = 7\n"          /* clave desconocida */
            "linea sin igual\n"                   /* basura */
            "escala = 99\n"                       /* fuera de rango */
            "audio = tal vez\n"                   /* no es un numero */
            "audio_latencia_ms = 80abc\n"         /* numero con cola */
            "=\n"                                 /* clave y valor vacios */
            "boton_b =\n"                         /* valor vacio */
            "audio_volumen = 55\n");              /* esta SI tiene que entrar */

        Config c;
        config_defaults(&c);
        CHECK_INT("archivo con errores: se lee igual", config_load(&c, PATH), 1);
        CHECK_STR("se respeta la clave buena, sin los espacios",
                  c.keys[CFG_BTN_A], "Q");
        CHECK_INT("escala fuera de rango: queda el valor por defecto", c.scale, 3);
        CHECK_INT("audio no numerico: queda el valor por defecto", c.audio_enabled, 1);
        CHECK_INT("numero con cola: queda el valor por defecto",
                  c.audio_latency_ms, 60);
        CHECK_STR("valor vacio: no borra el boton", c.keys[CFG_BTN_B], "X");
        CHECK_INT("la ultima clave buena se leyo: ningun error corto el archivo",
                  c.audio_volume, 55);
    }

    /* --- Un nombre de tecla mas largo que el buffer se trunca, no
     * desborda. --- */
    {
        write_file("boton_a = ESTE_NOMBRE_DE_TECLA_ES_RIDICULAMENTE_LARGO_Y_NO_ENTRA\n");
        Config c;
        config_defaults(&c);
        CHECK_INT("nombre larguisimo: se lee igual", config_load(&c, PATH), 1);
        check_true("nombre larguisimo: truncado y terminado",
                   strlen(c.keys[CFG_BTN_A]) == CFG_KEYNAME_MAX - 1);
    }

    /* --- Los limites de cada rango se aceptan (no hay off-by-one). --- */
    {
        write_file("escala = 1\naudio_latencia_ms = 15\naudio_volumen = 0\naudio = 0\n");
        Config c;
        config_defaults(&c);
        config_load(&c, PATH);
        CHECK_INT("limite inferior: escala 1", c.scale, 1);
        CHECK_INT("limite inferior: colchon 15", c.audio_latency_ms, 15);
        CHECK_INT("limite inferior: volumen 0", c.audio_volume, 0);

        write_file("escala = 6\naudio_latencia_ms = 500\naudio_volumen = 100\n");
        config_defaults(&c);
        config_load(&c, PATH);
        CHECK_INT("limite superior: escala 6", c.scale, 6);
        CHECK_INT("limite superior: colchon 500", c.audio_latency_ms, 500);
        CHECK_INT("limite superior: volumen 100", c.audio_volume, 100);
    }

    remove(PATH);

    if (g_failures == 0) {
        printf("OK: configuracion persistida -- valores por defecto, "
               "round-trip completo (nombres de tecla con espacios "
               "incluidos), y tolerancia real a un archivo editado a mano "
               "con comentarios, claves desconocidas, lineas sin '=', "
               "valores vacios, no numericos y fuera de rango, sin que "
               "ninguno corte la lectura del resto\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
