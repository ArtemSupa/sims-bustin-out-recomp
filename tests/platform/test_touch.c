/* Test de los controles tactiles (src/platform/touch.c) y de las
 * primitivas de dibujo que usan (src/platform/ui_draw.c).
 *
 * Lo que importa verificar, en orden de cuanto duele si se rompe:
 *
 *  1. Que los bits que devuelve coincidan con los del runtime. Si
 *     TOUCH_A no vale lo mismo que KEY_A, tocar A hace otra cosa y el
 *     sintoma es "los botones estan cambiados", que se investiga en el
 *     lugar equivocado.
 *  2. Que un toque en el centro de cada boton devuelva ESE boton y
 *     ninguno mas.
 *  3. Que las DIAGONALES de la cruceta funcionen. Sin solape entre las
 *     teclas hay que acertar la cruz exacta y el personaje se traba en
 *     las esquinas: es la queja numero uno de los controles tactiles y
 *     no se nota hasta que se juega.
 *  4. Que los controles NO se metan encima del juego cuando hay franjas
 *     al costado, y que SI lo hagan cuando no las hay.
 *  5. Que varios dedos a la vez se sumen (caminar y apretar A).
 *  6. Que el dibujo no se salga del lienzo (las primitivas recortan).
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "touch.h"
#include "ui_draw.h"
#include "input.h"

static int g_failures = 0;

#define CHECK(desc, actual, expected)                                        \
    do {                                                                     \
        unsigned long a_ = (unsigned long)(actual);                          \
        unsigned long e_ = (unsigned long)(expected);                        \
        if (a_ != e_) {                                                      \
            printf("FAIL: %s (obtenido=0x%lX, esperado=0x%lX)\n", desc, a_, e_); \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_true(const char *desc, int cond) {
    if (!cond) {
        printf("FAIL: %s\n", desc);
        g_failures++;
    }
}

/* Pantalla del telefono de prueba, en coordenadas del lienzo de la
 * interfaz: 2340x1080 reducido a alto 540. */
#define W 1170
#define H 540
/* El juego, 3:2, lo mas grande que entra en el alto. */
#define JH 540
#define JW 810
#define JX ((W - JW) / 2)
#define JY 0

static const TouchZona *zona_de(const TouchLayout *l, uint16_t keys) {
    for (int i = 0; i < l->n; i++) {
        if (l->zonas[i].keys == keys) {
            return &l->zonas[i];
        }
    }
    return NULL;
}

static const TouchZona *zona_accion(const TouchLayout *l, TouchAccion a) {
    for (int i = 0; i < l->n; i++) {
        if (l->zonas[i].accion == a) {
            return &l->zonas[i];
        }
    }
    return NULL;
}

static uint16_t tocar(const TouchLayout *l, int x, int y) {
    int p[2] = { x, y };
    return touch_keys(l, p, 1);
}

/* ------------------------------------------------------------------ */
/* Que UN dedo no apriete nunca dos cosas que no sean una diagonal      */
/* ------------------------------------------------------------------ */
/* Se barre la pantalla entera punto por punto. Es mucho mas util que
 * comparar rectangulos: las zonas redondas se tocan por la CAJA sin
 * tocarse de verdad, asi que un chequeo geometrico o deja pasar solapes
 * reales o inventa los que no existen. Lo que importa es lo unico que
 * el jugador puede notar -- que apoyar un dedo en un lugar mande dos
 * ordenes.
 *
 * Las diagonales de la cruceta SI son una combinacion legitima, y son a
 * proposito (ver touch.c). El resto no: apretar A y B a la vez, o
 * izquierda y derecha, o un boton de juego junto con el menu. */
static void barrido_sin_combinaciones_malas(const TouchLayout *l,
                                            int w, int h, const char *caso) {
    static const struct { uint16_t a, b; const char *nombre; } PROHIBIDAS[] = {
        { TOUCH_A, TOUCH_B, "A y B" },
        { TOUCH_L, TOUCH_R, "L y R" },
        { TOUCH_START, TOUCH_SELECT, "START y SELECT" },
        { TOUCH_UP, TOUCH_DOWN, "arriba y abajo" },
        { TOUCH_LEFT, TOUCH_RIGHT, "izquierda y derecha" },
        { TOUCH_A, TOUCH_UP, "A y la cruceta" },
        { TOUCH_START, TOUCH_A, "START y A" },
    };
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int p[2] = { x, y };
            uint16_t m = touch_keys(l, p, 1);
            for (size_t k = 0; k < sizeof(PROHIBIDAS) / sizeof(PROHIBIDAS[0]); k++) {
                if ((m & PROHIBIDAS[k].a) && (m & PROHIBIDAS[k].b)) {
                    printf("FAIL: %s -- un dedo en (%d,%d) aprieta %s\n",
                           caso, x, y, PROHIBIDAS[k].nombre);
                    g_failures++;
                    return;
                }
            }
            /* Y ningun boton de juego puede compartir lugar con una
             * accion del emulador: abrir el menu sin querer en medio de
             * una partida es de lo mas molesto. */
            if (m && touch_accion(l, p, 1) != TOUCH_ACCION_NINGUNA) {
                printf("FAIL: %s -- un dedo en (%d,%d) aprieta un boton Y una "
                       "accion\n", caso, x, y);
                g_failures++;
                return;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* 1. Los bits son los mismos que los del runtime                      */
/* ------------------------------------------------------------------ */
static void test_bits_coinciden(void) {
    /* touch.h repite los bits para no acoplarse a input.h. Repetir un
     * valor es exactamente como se desincronizan dos archivos, asi que
     * el test los ata: si alguien cambia uno, esto falla. */
    CHECK("TOUCH_A == KEY_A",           TOUCH_A,      KEY_A);
    CHECK("TOUCH_B == KEY_B",           TOUCH_B,      KEY_B);
    CHECK("TOUCH_SELECT == KEY_SELECT", TOUCH_SELECT, KEY_SELECT);
    CHECK("TOUCH_START == KEY_START",   TOUCH_START,  KEY_START);
    CHECK("TOUCH_RIGHT == KEY_RIGHT",   TOUCH_RIGHT,  KEY_RIGHT);
    CHECK("TOUCH_LEFT == KEY_LEFT",     TOUCH_LEFT,   KEY_LEFT);
    CHECK("TOUCH_UP == KEY_UP",         TOUCH_UP,     KEY_UP);
    CHECK("TOUCH_DOWN == KEY_DOWN",     TOUCH_DOWN,   KEY_DOWN);
    CHECK("TOUCH_R == KEY_R",           TOUCH_R,      KEY_R);
    CHECK("TOUCH_L == KEY_L",           TOUCH_L,      KEY_L);
}

/* ------------------------------------------------------------------ */
/* 2. Cada boton responde en su centro, y solo el                      */
/* ------------------------------------------------------------------ */
static void test_cada_boton(void) {
    TouchLayout l;
    touch_layout(W, H, JX, JY, JW, JH, &l);
    check_true("hay zonas", l.n >= 10);

    static const struct { uint16_t k; const char *nombre; } BOTONES[] = {
        { TOUCH_UP, "arriba" }, { TOUCH_DOWN, "abajo" },
        { TOUCH_LEFT, "izq" },  { TOUCH_RIGHT, "der" },
        { TOUCH_A, "A" },       { TOUCH_B, "B" },
        { TOUCH_L, "L" },       { TOUCH_R, "R" },
        { TOUCH_START, "START" }, { TOUCH_SELECT, "SELECT" },
    };
    for (size_t i = 0; i < sizeof(BOTONES) / sizeof(BOTONES[0]); i++) {
        const TouchZona *z = zona_de(&l, BOTONES[i].k);
        char desc[96];
        snprintf(desc, sizeof(desc), "existe la zona de %s", BOTONES[i].nombre);
        check_true(desc, z != NULL);
        if (!z) { continue; }
        int cx = z->redonda ? z->cx : z->x + z->w / 2;
        int cy = z->redonda ? z->cy : z->y + z->h / 2;
        uint16_t m = tocar(&l, cx, cy);
        snprintf(desc, sizeof(desc), "el centro de %s da %s y nada mas",
                 BOTONES[i].nombre, BOTONES[i].nombre);
        CHECK(desc, m, BOTONES[i].k);
    }
}

/* ------------------------------------------------------------------ */
/* 3. Diagonales                                                       */
/* ------------------------------------------------------------------ */
static void test_diagonales(void) {
    TouchLayout l;
    touch_layout(W, H, JX, JY, JW, JH, &l);
    const TouchZona *arriba = zona_de(&l, TOUCH_UP);
    const TouchZona *izq = zona_de(&l, TOUCH_LEFT);
    check_true("estan arriba e izquierda", arriba && izq);
    if (!arriba || !izq) { return; }

    const TouchZona *abajo = zona_de(&l, TOUCH_DOWN);
    const TouchZona *der = zona_de(&l, TOUCH_RIGHT);
    check_true("estan abajo y derecha", abajo && der);
    if (!abajo || !der) { return; }

    /* Las cuatro diagonales son zonas PROPIAS y visibles, no un hueco
     * entre dos brazos. El usuario las pidio asi despues de probar los
     * controles, y tiene razon: un control tactil no tiene relieve, asi
     * que una direccion que no se dibuja es una direccion que nadie sabe
     * que esta.
     *
     * Se comprueba en el CENTRO de cada una, que es donde cae el dedo, y
     * que la pieza tenga tamanio DIBUJADO de verdad (el area sensible
     * sola no se ve). */
    static const struct { uint16_t k; const char *nombre; } DIAGONALES[] = {
        { TOUCH_UP   | TOUCH_LEFT,  "arriba-izquierda" },
        { TOUCH_UP   | TOUCH_RIGHT, "arriba-derecha" },
        { TOUCH_DOWN | TOUCH_LEFT,  "abajo-izquierda" },
        { TOUCH_DOWN | TOUCH_RIGHT, "abajo-derecha" },
    };
    for (size_t i = 0; i < sizeof(DIAGONALES) / sizeof(DIAGONALES[0]); i++) {
        const TouchZona *z = zona_de(&l, DIAGONALES[i].k);
        char desc[96];
        snprintf(desc, sizeof(desc), "existe la diagonal %s",
                 DIAGONALES[i].nombre);
        check_true(desc, z != NULL);
        if (!z) { continue; }
        snprintf(desc, sizeof(desc), "el centro de %s da las dos teclas",
                 DIAGONALES[i].nombre);
        CHECK(desc, tocar(&l, z->x + z->w / 2, z->y + z->h / 2),
              DIAGONALES[i].k);
        snprintf(desc, sizeof(desc), "la diagonal %s se DIBUJA",
                 DIAGONALES[i].nombre);
        check_true(desc, z->dw > 4 && z->dh > 4);
    }

    /* Y las nueve celdas cubren la cruceta SIN huecos muertos: un hueco
     * entre dos celdas cae justo donde el dedo pasa al girar. */
    for (int yy = arriba->y; yy < abajo->y + abajo->h; yy++) {
        for (int xx = izq->x; xx < der->x + der->w; xx++) {
            if (tocar(&l, xx, yy) != 0) { continue; }
            /* El centro de la cruz no manda nada, a proposito. */
            if (xx >= izq->x + izq->w && xx < der->x &&
                yy >= arriba->y + arriba->h && yy < abajo->y) {
                continue;
            }
            printf("FAIL: hueco muerto en la cruceta en (%d,%d)\n", xx, yy);
            g_failures++;
            yy = abajo->y + abajo->h;
            break;
        }
    }

    /* Y arriba y abajo NUNCA a la vez: si el solape fuera tan grande que
     * se tocaran entre opuestas, el personaje recibiria ordenes
     * contradictorias. */
    int cx = (arriba->x + arriba->w / 2);
    for (int yy = arriba->y; yy < abajo->y + abajo->h; yy++) {
        uint16_t mm = tocar(&l, cx, yy);
        if ((mm & TOUCH_UP) && (mm & TOUCH_DOWN)) {
            printf("FAIL: arriba y abajo a la vez en y=%d\n", yy);
            g_failures++;
            break;
        }
    }
}

/* ------------------------------------------------------------------ */
/* 4. No tapar el juego si hay franjas                                 */
/* ------------------------------------------------------------------ */
static void test_no_tapa_el_juego(void) {
    TouchLayout l;
    touch_layout(W, H, JX, JY, JW, JH, &l);
    CHECK("con franjas anchas NO se dibuja encima del juego",
          l.sobre_el_juego, 0);
    for (int i = 0; i < l.n; i++) {
        const TouchZona *z = &l.zonas[i];
        int derecha = z->x + z->w;
        int invade = (derecha > JX && z->x < JX + JW);
        if (invade) {
            printf("FAIL: la zona %d (%s) invade el juego: x=%d..%d, juego=%d..%d\n",
                   i, z->etiqueta ? z->etiqueta : "?", z->x, derecha, JX, JX + JW);
            g_failures++;
        }
    }

    barrido_sin_combinaciones_malas(&l, W, H, "horizontal");

    /* Una pantalla 4:3 no deja franjas utiles: ahi SI se dibuja encima,
     * que es mejor que botones que no entran. */
    TouchLayout l43;
    touch_layout(720, 540, 45, 0, 630, 420, &l43);
    CHECK("sin franjas utiles se pasa a dibujar encima del juego",
          l43.sobre_el_juego, 1);
    check_true("y sigue habiendo todos los botones", l43.n >= 10);
}

/* ------------------------------------------------------------------ */
/* 5. Varios dedos                                                     */
/* ------------------------------------------------------------------ */
static void test_varios_dedos(void) {
    TouchLayout l;
    touch_layout(W, H, JX, JY, JW, JH, &l);
    const TouchZona *der = zona_de(&l, TOUCH_RIGHT);
    const TouchZona *a = zona_de(&l, TOUCH_A);
    check_true("estan derecha y A", der && a);
    if (!der || !a) { return; }

    int p[4] = { der->x + der->w / 2, der->y + der->h / 2, a->cx, a->cy };
    CHECK("caminar a la derecha y apretar A a la vez",
          touch_keys(&l, p, 2), (uint16_t)(TOUCH_RIGHT | TOUCH_A));

    /* Un dedo en el medio del juego no activa nada. */
    int fuera[2] = { JX + JW / 2, JY + JH / 2 };
    CHECK("tocar el juego no aprieta ningun boton",
          touch_keys(&l, fuera, 1), 0);
}

/* ------------------------------------------------------------------ */
/* Acciones del emulador                                               */
/* ------------------------------------------------------------------ */
static void test_acciones(void) {
    TouchLayout l;
    touch_layout(W, H, JX, JY, JW, JH, &l);
    const TouchZona *menu = zona_accion(&l, TOUCH_ACCION_MENU);
    const TouchZona *turbo = zona_accion(&l, TOUCH_ACCION_TURBO);
    check_true("existe el boton de menu", menu != NULL);
    check_true("existe el boton de turbo", turbo != NULL);
    if (!menu || !turbo) { return; }

    int p[2] = { menu->cx, menu->cy };
    CHECK("tocar MENU da la accion de menu",
          touch_accion(&l, p, 1), TOUCH_ACCION_MENU);
    CHECK("y NO aprieta ningun boton del juego", touch_keys(&l, p, 1), 0);

    int q[2] = { turbo->cx, turbo->cy };
    CHECK("tocar FF da la accion de turbo",
          touch_accion(&l, q, 1), TOUCH_ACCION_TURBO);

    /* Las acciones no pueden caer encima de un boton de juego: abrir el
     * menu sin querer en medio de una partida es de lo mas molesto. */
    for (int i = 0; i < l.n; i++) {
        const TouchZona *z = &l.zonas[i];
        if (!z->keys) { continue; }
        for (int j = 0; j < l.n; j++) {
            const TouchZona *o = &l.zonas[j];
            if (o->accion == TOUCH_ACCION_NINGUNA) { continue; }
            int solapa = !(z->x + z->w <= o->x || o->x + o->w <= z->x ||
                           z->y + z->h <= o->y || o->y + o->h <= z->y);
            if (solapa) {
                printf("FAIL: la accion %s se solapa con un boton de juego\n",
                       o->etiqueta ? o->etiqueta : "?");
                g_failures++;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* 6. El dibujo recorta                                                */
/* ------------------------------------------------------------------ */
static uint32_t g_lienzo[H][W];

static void test_dibujo_recorta(void) {
    memset(g_lienzo, 0, sizeof(g_lienzo));
    /* Formas enteramente fuera, a medias, y gigantes: ninguna puede
     * escribir fuera del buffer. Si lo hiciera, el sintoma seria
     * corrupcion de memoria en otro lado, imposible de rastrear. */
    ui_fill_rect((uint32_t *)g_lienzo, W, H, -500, -500, 100, 100, 0xFFFFFFFFu);
    ui_fill_rect((uint32_t *)g_lienzo, W, H, W + 10, H + 10, 100, 100, 0xFFFFFFFFu);
    ui_round_rect((uint32_t *)g_lienzo, W, H, -20, -20, W + 40, H + 40, 30, 0x40FFFFFFu);
    ui_circle((uint32_t *)g_lienzo, W, H, -5, -5, 40, 0xFFFFFFFFu);
    ui_text((uint32_t *)g_lienzo, W, H, W - 10, H - 4, "DESBORDA", 4,
            0xFFFFFFFFu, 1);
    printf("  (si esto no se cayo, el recorte anda)\n");

    /* Y que efectivamente dibuje algo donde corresponde. */
    memset(g_lienzo, 0, sizeof(g_lienzo));
    ui_fill_rect((uint32_t *)g_lienzo, W, H, 10, 10, 20, 20, 0xFF112233u);
    CHECK("fill_rect pinta adentro", g_lienzo[15][15], 0xFF112233u);
    CHECK("y no pinta afuera", g_lienzo[5][5], 0u);

    /* La mezcla con alfa: medio blanco sobre negro da gris medio. */
    memset(g_lienzo, 0, sizeof(g_lienzo));
    ui_fill_rect((uint32_t *)g_lienzo, W, H, 0, 0, 4, 4, 0xFF000000u);
    ui_fill_rect((uint32_t *)g_lienzo, W, H, 0, 0, 4, 4, 0x80FFFFFFu);
    uint32_t v = g_lienzo[1][1] & 0xFFu;
    check_true("alfa 0x80 de blanco sobre negro da ~128", v >= 126 && v <= 130);
}

static void test_render_no_crashea(void) {
    TouchLayout l;
    touch_layout(W, H, JX, JY, JW, JH, &l);
    memset(g_lienzo, 0, sizeof(g_lienzo));
    touch_render((uint32_t *)g_lienzo, W, H, &l, TOUCH_A | TOUCH_LEFT,
                 TOUCH_ACCION_NINGUNA);

    /* Que haya dibujado DE VERDAD en las dos franjas, no solo que no se
     * haya caido: un layout con las zonas en (0,0) pasaria un test que
     * solo mire que no crashea. */
    int pintados_izq = 0, pintados_der = 0, pintados_juego = 0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (g_lienzo[y][x] == 0u) { continue; }
            if (x < JX)                 { pintados_izq++; }
            else if (x >= JX + JW)      { pintados_der++; }
            else                        { pintados_juego++; }
        }
    }
    check_true("dibujo en la franja izquierda", pintados_izq > 500);
    check_true("dibujo en la franja derecha", pintados_der > 500);
    CHECK("no dibujo NADA encima del juego", pintados_juego, 0);
}

/* ------------------------------------------------------------------ */
/* Telefono PARADO: los controles van en el negro de ABAJO              */
/* ------------------------------------------------------------------ */
/* Lo pidio el usuario despues de verlo en el telefono real, y tenia
 * razon: en vertical no sobra nada a los costados pero sobra muchisimo
 * arriba y abajo (el juego ocupa un tercio de la altura). La primera
 * version solo miraba las franjas laterales, no las encontraba, y
 * mandaba todo a dibujarse ENCIMA del juego -- y encimado entre si
 * ademas: SELECT quedaba sobre la cruceta y START sobre A/B. */
static void test_vertical(void) {
    /* Pantalla de 1080x2340 llevada al lienzo de alto 540: 249x540.
     * El juego, 3:2, entra por ancho: 249x166, centrado. */
    const int vw = 249, vh = 540;
    const int jw = 249, jh = 166;
    const int jx = 0, jy = (vh - jh) / 2;

    TouchLayout l;
    touch_layout(vw, vh, jx, jy, jw, jh, &l);

    CHECK("en vertical NO se dibuja encima del juego", l.sobre_el_juego, 0);
    check_true("siguen estando todos los botones", l.n >= 10);

    /* Ni un boton puede invadir el rectangulo del juego. */
    for (int i = 0; i < l.n; i++) {
        const TouchZona *z = &l.zonas[i];
        if (!(z->dy + z->dh <= jy || z->dy >= jy + jh)) {
            printf("FAIL: la zona %d invade el juego: y=%d..%d, juego=%d..%d\n",
                   i, z->dy, z->dy + z->dh, jy, jy + jh);
            g_failures++;
            break;
        }
    }

    barrido_sin_combinaciones_malas(&l, vw, vh, "vertical");

    /* Y nada se sale del lienzo. */
    for (int i = 0; i < l.n; i++) {
        const TouchZona *z = &l.zonas[i];
        if (z->dx < 0 || z->dy < 0 || z->dx + z->dw > vw || z->dy + z->dh > vh) {
            printf("FAIL: la zona %d se sale del lienzo vertical: %d,%d %dx%d\n",
                   i, z->dx, z->dy, z->dw, z->dh);
            g_failures++;
            break;
        }
    }

    /* Los botones siguen respondiendo donde se ven. */
    const TouchZona *a = zona_de(&l, TOUCH_A);
    const TouchZona *arr = zona_de(&l, TOUCH_UP);
    check_true("hay A y arriba en vertical", a && arr);
    if (a) {
        CHECK("A responde en vertical", tocar(&l, a->cx, a->cy), TOUCH_A);
    }
    if (arr) {
        CHECK("arriba responde en vertical",
              tocar(&l, arr->dx + arr->dw / 2, arr->dy + arr->dh / 2),
              TOUCH_UP);
    }
}

int main(void) {
    test_bits_coinciden();
    test_vertical();
    test_cada_boton();
    test_diagonales();
    test_no_tapa_el_juego();
    test_varios_dedos();
    test_acciones();
    test_dibujo_recorta();
    test_render_no_crashea();

    if (g_failures == 0) {
        printf("OK: controles tactiles -- bits atados a los del runtime, cada "
               "boton en su centro, diagonales de la cruceta, sin tapar el "
               "juego cuando hay franjas ni en vertical (ahi van en el negro "
               "de abajo, sin encimarse), varios dedos, y el dibujo recorta\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
