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

    /* La esquina entre arriba e izquierda: el punto donde se tocan los
     * dos rectangulos. Un dedo ahi tiene que dar las DOS. */
    int x = izq->x + izq->w - 1;
    int y = arriba->y + arriba->h - 1;
    uint16_t m = tocar(&l, x, y);
    CHECK("la esquina arriba-izquierda da las dos teclas",
          m, (uint16_t)(TOUCH_UP | TOUCH_LEFT));

    const TouchZona *abajo = zona_de(&l, TOUCH_DOWN);
    const TouchZona *der = zona_de(&l, TOUCH_RIGHT);
    if (abajo && der) {
        int x2 = der->x;
        int y2 = abajo->y;
        uint16_t m2 = tocar(&l, x2, y2);
        CHECK("la esquina abajo-derecha da las dos teclas",
              m2, (uint16_t)(TOUCH_DOWN | TOUCH_RIGHT));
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

int main(void) {
    test_bits_coinciden();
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
               "juego cuando hay franjas, varios dedos, y el dibujo recorta\n");
        return 0;
    }
    printf("%d test(s) fallaron\n", g_failures);
    return 1;
}
