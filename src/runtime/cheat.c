#include "cheat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bus.h"

static Cheat    g_cheats[CHEAT_MAX];
static int      g_count = 0;
static uint64_t g_applied = 0;

/* Regiones donde SI tiene sentido escribir un cheat. Son las de RAM: lo
 * que el juego usa para sus variables, mas las de video por si alguien
 * quiere jugar con paletas o sprites.
 *
 * Quedan afuera a proposito:
 *  - la ROM, que es de solo lectura (escribirla no hace nada, y aceptarlo
 *    esconderia un error de tipeo);
 *  - los registros de I/O en 0x04000000, donde una direccion equivocada
 *    puede disparar un DMA o reprogramar un timer. El sintoma de eso seria
 *    indistinguible de un bug del emulador, y perseguirlo cuesta horas. */
static int address_is_writable_ram(uint32_t addr) {
    return (addr >= UINT32_C(0x02000000) && addr < UINT32_C(0x02040000)) || /* EWRAM */
           (addr >= UINT32_C(0x03000000) && addr < UINT32_C(0x03008000)) || /* IWRAM */
           (addr >= UINT32_C(0x05000000) && addr < UINT32_C(0x05000400)) || /* paleta */
           (addr >= UINT32_C(0x06000000) && addr < UINT32_C(0x06018000)) || /* VRAM */
           (addr >= UINT32_C(0x07000000) && addr < UINT32_C(0x07000400));   /* OAM */
}

void cheat_reset(void) {
    memset(g_cheats, 0, sizeof(g_cheats));
    g_count = 0;
}

int cheat_count(void) {
    return g_count;
}

const Cheat *cheat_at(int index) {
    if (index < 0 || index >= g_count) {
        return NULL;
    }
    return &g_cheats[index];
}

int cheat_set_enabled(int index, int enabled) {
    if (index < 0 || index >= g_count) {
        return 0;
    }
    g_cheats[index].enabled = enabled ? 1 : 0;
    return 1;
}

int cheat_add(const char *name, int enabled) {
    if (g_count >= CHEAT_MAX) {
        return -1;
    }
    Cheat *c = &g_cheats[g_count];
    memset(c, 0, sizeof(*c));
    snprintf(c->name, CHEAT_NAME_MAX, "%s", (name && name[0]) ? name : "(sin nombre)");
    c->enabled = enabled ? 1 : 0;
    return g_count++;
}

int cheat_parse_gameshark(uint32_t word1, uint32_t word2, CheatPoke *out) {
    /* GameShark Advance: el digito mas alto de la primera palabra es el
     * tipo y los otros siete son la direccion. Solo se aceptan los tres
     * tipos de escritura directa de un valor constante; los demas (los
     * condicionales, los de "slide", los de enganche) necesitarian un
     * interprete de codigos entero y no existen todavia. */
    uint32_t tipo = word1 >> 28;
    uint32_t dir = word1 & UINT32_C(0x0FFFFFFF);
    uint8_t ancho;
    uint32_t valor;
    switch (tipo) {
    case 0: ancho = 8;  valor = word2 & UINT32_C(0xFF); break;
    case 1: ancho = 16; valor = word2 & UINT32_C(0xFFFF); break;
    case 2: ancho = 32; valor = word2; break;
    default: return 0;
    }
    if (!address_is_writable_ram(dir)) {
        return 0;
    }
    out->address = dir;
    out->value = valor;
    out->width = ancho;
    return 1;
}

int cheat_add_poke(int index, uint32_t address, uint32_t value, uint8_t width) {
    if (index < 0 || index >= g_count) {
        return -1;
    }
    Cheat *c = &g_cheats[index];
    if (c->poke_count >= CHEAT_MAX_POKES) {
        return -1;
    }
    if (width != 8 && width != 16 && width != 32) {
        return 0;
    }
    if (!address_is_writable_ram(address)) {
        return 0;
    }
    c->pokes[c->poke_count].address = address;
    c->pokes[c->poke_count].value = value;
    c->pokes[c->poke_count].width = width;
    c->poke_count++;
    return 1;
}

void cheat_apply(void) {
    for (int i = 0; i < g_count; i++) {
        const Cheat *c = &g_cheats[i];
        if (!c->enabled) {
            continue;
        }
        for (int p = 0; p < c->poke_count; p++) {
            const CheatPoke *k = &c->pokes[p];
            switch (k->width) {
            case 8:  mem_write8(k->address, (uint8_t)k->value); break;
            case 16: mem_write16(k->address, (uint16_t)k->value); break;
            default: mem_write32(k->address, k->value); break;
            }
            g_applied++;
        }
    }
}

uint64_t cheat_pokes_applied(void) {
    return g_applied;
}

/* ------------------------------------------------------------------ */
/* Archivo                                                             */
/* ------------------------------------------------------------------ */

static void trim(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n')) {
        s[--n] = '\0';
    }
    size_t lead = 0;
    while (s[lead] == ' ' || s[lead] == '\t') {
        lead++;
    }
    if (lead > 0) {
        memmove(s, s + lead, n - lead + 1);
    }
}

/* Entero en la base pedida. `base_defecto` es la que se usa cuando el
 * texto no trae marca; un `0x` adelante o una `h` atras fuerzan hexa.
 * Devuelve 0 si el texto no es un numero limpio. */
static int parse_in_base(const char *text, int base_defecto, uint32_t *out) {
    if (!text || !text[0]) {
        return 0;
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", text);
    trim(buf);
    size_t n = strlen(buf);
    int base = base_defecto;
    if (n > 2 && buf[0] == '0' && (buf[1] == 'x' || buf[1] == 'X')) {
        base = 16;
    } else if (n > 1 && (buf[n - 1] == 'h' || buf[n - 1] == 'H')) {
        base = 16;
        buf[n - 1] = '\0';
    }
    char *end = NULL;
    unsigned long v = strtoul(buf, &end, base);
    if (end == buf) {
        return 0;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0') {
        return 0;
    }
    *out = (uint32_t)v;
    return 1;
}

/* Una DIRECCION siempre es hexadecimal, con o sin `0x`. Es la convencion
 * universal de los cheats de consola, y tratarla como decimal (que es lo
 * que hacia la primera version de esto) convierte `02002004` en
 * 0x001E8C54: una direccion que ni siquiera es RAM, asi que el cheat se
 * rechaza y el usuario no entiende por que. Lo encontro el test. */
static int parse_address(const char *text, uint32_t *out) {
    return parse_in_base(text, 16, out);
}

/* Un VALOR, en cambio, se escribe de las dos formas segun de donde salga:
 * "999999" de dinero es decimal y "0xFF" de un contador es hexa. Decimal
 * por defecto, hexa con marca explicita. */
static int parse_value(const char *text, uint32_t *out) {
    return parse_in_base(text, 10, out);
}

int cheat_load_file(const char *path) {
    if (!path || !path[0]) {
        return 0;
    }
    FILE *f = fopen(path, "r");
    if (!f) {
        return 0; /* no existe: no es error */
    }

    int leidos = 0;
    int actual = -1;   /* indice del cheat que se esta armando */
    int linea = 0;
    char buf[256];
    while (fgets(buf, sizeof(buf), f)) {
        linea++;
        trim(buf);
        if (buf[0] == '\0' || buf[0] == '#' || buf[0] == ';') {
            continue;
        }

        /* [Nombre del cheat] abre uno nuevo. */
        if (buf[0] == '[') {
            char *cierre = strchr(buf, ']');
            if (!cierre) {
                fprintf(stderr, "cheats: linea %d: falta el ']' -- se ignora\n", linea);
                continue;
            }
            *cierre = '\0';
            char *nombre = buf + 1;
            trim(nombre);
            actual = cheat_add(nombre, 0);
            if (actual < 0) {
                fprintf(stderr, "cheats: no entran mas de %d cheats; se ignora "
                                "\"%s\"\n", CHEAT_MAX, nombre);
            } else {
                leidos++;
            }
            continue;
        }

        char *eq = strchr(buf, '=');
        if (!eq) {
            /* Sin '=': puede ser un codigo GameShark de dos palabras. */
            uint32_t w1 = 0, w2 = 0;
            char extra[8];
            if (sscanf(buf, "%8x %8x %7s", &w1, &w2, extra) == 2) {
                if (actual < 0) {
                    fprintf(stderr, "cheats: linea %d: hay un codigo antes del "
                                    "primer [nombre] -- se ignora\n", linea);
                    continue;
                }
                CheatPoke pk;
                if (!cheat_parse_gameshark(w1, w2, &pk)) {
                    fprintf(stderr, "cheats: linea %d: \"%08X %08X\" no es un "
                                    "codigo que se pueda usar. Si su direccion "
                                    "no cae en RAM, lo mas probable es que este "
                                    "CIFRADO (GameShark/Action Replay v3), que "
                                    "todavia no se soporta\n", linea, w1, w2);
                    continue;
                }
                if (cheat_add_poke(actual, pk.address, pk.value, pk.width) != 1) {
                    fprintf(stderr, "cheats: linea %d: no se pudo agregar el "
                                    "codigo\n", linea);
                }
                continue;
            }
            fprintf(stderr, "cheats: linea %d: no es ni [nombre] ni "
                            "\"direccion:ancho = valor\" ni un codigo "
                            "GameShark -- se ignora\n", linea);
            continue;
        }
        *eq = '\0';
        char *izq = buf;
        char *der = eq + 1;
        trim(izq);
        trim(der);

        if (actual < 0) {
            fprintf(stderr, "cheats: linea %d: hay datos antes del primer "
                            "[nombre] -- se ignoran\n", linea);
            continue;
        }

        /* activo = 0/1 */
        if (strcmp(izq, "activo") == 0) {
            uint32_t v = 0;
            if (parse_value(der, &v)) {
                g_cheats[actual].enabled = (v != 0);
            } else {
                fprintf(stderr, "cheats: linea %d: \"activo\" tiene que ser 0 o 1\n", linea);
            }
            continue;
        }

        /* direccion:ancho = valor */
        char *dospuntos = strchr(izq, ':');
        uint32_t ancho = 32;
        if (dospuntos) {
            *dospuntos = '\0';
            uint32_t a = 0;
            if (!parse_value(dospuntos + 1, &a) || (a != 8 && a != 16 && a != 32)) {
                fprintf(stderr, "cheats: linea %d: el ancho tiene que ser 8, 16 "
                                "o 32 -- se ignora\n", linea);
                continue;
            }
            ancho = a;
        }
        trim(izq);
        uint32_t dir = 0, val = 0;
        if (!parse_address(izq, &dir)) {
            fprintf(stderr, "cheats: linea %d: \"%s\" no es una direccion -- se "
                            "ignora\n", linea, izq);
            continue;
        }
        if (!parse_value(der, &val)) {
            fprintf(stderr, "cheats: linea %d: \"%s\" no es un valor -- se "
                            "ignora\n", linea, der);
            continue;
        }
        int r = cheat_add_poke(actual, dir, val, (uint8_t)ancho);
        if (r == 0) {
            fprintf(stderr, "cheats: linea %d: 0x%08X no es RAM escribible -- se "
                            "ignora (solo EWRAM, IWRAM, paleta, VRAM y OAM; la "
                            "ROM y los registros de I/O quedan afuera a "
                            "proposito)\n", linea, dir);
        } else if (r < 0) {
            fprintf(stderr, "cheats: linea %d: ese cheat ya tiene %d escrituras\n",
                    linea, CHEAT_MAX_POKES);
        }
    }

    int bad = ferror(f) != 0;
    fclose(f);
    return bad ? -1 : leidos;
}

int cheat_save_file(const char *path) {
    if (!path || !path[0]) {
        return -1;
    }
    FILE *f = fopen(path, "w");
    if (!f) {
        return -1;
    }
    fprintf(f, "# Cheats de The Sims: Bustin' Out (recomp).\n");
    fprintf(f, "#\n");
    fprintf(f, "# Formato:\n");
    fprintf(f, "#\n");
    fprintf(f, "#   [Nombre que se ve en el menu]\n");
    fprintf(f, "#   activo = 1\n");
    fprintf(f, "#   02001234:32 = 999999\n");
    fprintf(f, "#\n");
    fprintf(f, "# Cada linea de escritura es  direccion:ancho = valor .\n");
    fprintf(f, "# El ancho es 8, 16 o 32 bits.\n");
    fprintf(f, "#\n");
    fprintf(f, "# La DIRECCION siempre se lee en hexadecimal, con o sin 0x.\n");
    fprintf(f, "# El VALOR se lee en decimal, salvo que lleve 0x adelante o h\n");
    fprintf(f, "# atras. Asi el dinero se escribe 999999 y un contador 0xFF,\n");
    fprintf(f, "# cada uno como uno espera.\n");
    fprintf(f, "#\n");
    fprintf(f, "# Tambien se aceptan codigos GameShark tal cual, en una\n");
    fprintf(f, "# linea de dos palabras:  13003954 0000FFFF\n");
    fprintf(f, "# (tipo 1 = 16 bits, direccion 0x03003954, valor 0xFFFF).\n");
    fprintf(f, "# Los codigos CIFRADOS (GameShark v3) no se soportan: se\n");
    fprintf(f, "# reconocen porque su direccion no cae en RAM.\n");
    fprintf(f, "#\n");
    fprintf(f, "# Las escrituras se aplican UNA VEZ POR FRAME, que es como\n");
    fprintf(f, "# funcionan los cheats de verdad: el juego recalcula sus\n");
    fprintf(f, "# variables todo el tiempo, y si el valor se escribiera una\n");
    fprintf(f, "# sola vez duraria hasta que el juego la vuelva a tocar.\n");
    fprintf(f, "#\n");
    fprintf(f, "# Solo se puede escribir RAM: EWRAM (0x02000000), IWRAM\n");
    fprintf(f, "# (0x03000000), paleta, VRAM y OAM. La ROM y los registros de\n");
    fprintf(f, "# I/O estan excluidos a proposito.\n");
    fprintf(f, "#\n");
    fprintf(f, "# El juego reescribe este archivo cuando se prende o apaga un\n");
    fprintf(f, "# cheat desde su menu, asi que los comentarios propios que se\n");
    fprintf(f, "# agreguen aca se pierden.\n");

    for (int i = 0; i < g_count; i++) {
        const Cheat *c = &g_cheats[i];
        fprintf(f, "\n[%s]\n", c->name);
        fprintf(f, "activo = %d\n", c->enabled);
        for (int p = 0; p < c->poke_count; p++) {
            fprintf(f, "0x%08X:%u = 0x%X\n", c->pokes[p].address,
                    (unsigned)c->pokes[p].width, c->pokes[p].value);
        }
    }

    int bad = (fflush(f) != 0);
    if (fclose(f) != 0) {
        bad = 1;
    }
    return bad ? -1 : 1;
}
