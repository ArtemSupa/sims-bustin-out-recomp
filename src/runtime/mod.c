#include "mod.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bus.h"

/* Ventana de ROM en el mapa del GBA (wait-state 0). Se acepta tanto la
 * direccion como el offset crudo, ver el comentario de formato en mod.h. */
#define ROM_BASE        UINT32_C(0x08000000)
#define ROM_WINDOW_SIZE UINT32_C(0x02000000)

static Mod      g_mods[MOD_MAX];
static int      g_mod_count;
static int      g_applied;
static uint32_t g_last_code_bytes;

/* Arena unico de bytes de parche. Crece de a potencias de dos; nunca se
 * encoge salvo en mod_reset(). Los ModPatch guardan un INDICE y no un
 * puntero justamente por esto: un realloc mueve el bloque, y un puntero
 * guardado quedaria apuntando a memoria liberada. Ese bug es silencioso
 * hasta que el arena crece, o sea hasta que alguien cargue un mod grande
 * y no antes -- imposible de encontrar despues. */
static uint8_t *g_arena;
static uint32_t g_arena_used;
static uint32_t g_arena_cap;

static const ModCodeRange *g_code_ranges;
static int                 g_code_range_count;

/* Mientras se lee un `parche = archivo`, los trozos que entren se marcan
 * como "vienen de archivo" para que mod_save_file() los represente con la
 * referencia y no con un volcado de bytes. Es un flag y no un parametro
 * de mod_add_patch() porque quien lo pone (load_text) y quien lo usa
 * (load_ips, varios niveles abajo) estan separados por la recursion del
 * formato, y pasarlo a mano por toda la cadena ensuciaria la API publica
 * para un detalle de como se guarda. */
static int g_reading_from_file;

void mod_reset(void) {
    memset(g_mods, 0, sizeof(g_mods));
    g_mod_count = 0;
    g_applied = 0;
    free(g_arena);
    g_arena = NULL;
    g_arena_used = 0;
    g_arena_cap = 0;
    g_reading_from_file = 0;
    g_last_code_bytes = 0;
}

int mod_count(void) {
    return g_mod_count;
}

const Mod *mod_at(int index) {
    if (index < 0 || index >= g_mod_count) {
        return NULL;
    }
    return &g_mods[index];
}

int mod_set_enabled(int index, int enabled) {
    if (index < 0 || index >= g_mod_count) {
        return 0;
    }
    g_mods[index].enabled = enabled ? 1 : 0;
    return 1;
}

int mod_add(const char *name, int enabled) {
    if (g_mod_count >= MOD_MAX) {
        return -1;
    }
    Mod *m = &g_mods[g_mod_count];
    memset(m, 0, sizeof(*m));
    snprintf(m->name, sizeof(m->name), "%s", name ? name : "sin nombre");
    m->enabled = enabled ? 1 : 0;
    return g_mod_count++;
}

/* ------------------------------------------------------------------ */
/* Rangos de codigo lifteado                                           */
/* ------------------------------------------------------------------ */
void mod_set_code_ranges(const ModCodeRange *ranges, int count) {
    g_code_ranges = (count > 0) ? ranges : NULL;
    g_code_range_count = (count > 0) ? count : 0;
}

uint32_t mod_code_overlap(uint32_t offset, uint32_t length) {
    if (!g_code_ranges || length == 0) {
        return 0;
    }
    /* Suma byte a byte de las intersecciones. Los rangos pueden
     * solaparse entre si (en este proyecto hay 11 solapes conocidos en
     * symbols/functions.csv), asi que sumar los largos de cada
     * interseccion contaria bytes dos veces y el aviso diria mas bytes de
     * los que el parche tiene. Con un recorrido por rango, quedandose con
     * la union, el numero es el de verdad. */
    uint32_t end = offset + length;
    uint32_t covered = 0;
    for (uint32_t pos = offset; pos < end; pos++) {
        for (int i = 0; i < g_code_range_count; i++) {
            if (pos >= g_code_ranges[i].start && pos < g_code_ranges[i].end) {
                covered++;
                break;
            }
        }
    }
    return covered;
}

/* ------------------------------------------------------------------ */
/* Parches                                                             */
/* ------------------------------------------------------------------ */
/* Lleva una direccion del mapa del GBA a offset dentro del archivo. Deja
 * pasar un offset crudo sin tocarlo. */
static uint32_t to_rom_offset(uint32_t address) {
    if (address >= ROM_BASE && address < ROM_BASE + ROM_WINDOW_SIZE) {
        return address - ROM_BASE;
    }
    return address;
}

static int arena_reserve(uint32_t extra) {
    if (g_arena_used + extra <= g_arena_cap) {
        return 1;
    }
    uint32_t cap = g_arena_cap ? g_arena_cap : 1024u;
    while (cap < g_arena_used + extra) {
        if (cap > UINT32_C(0x40000000)) { return 0; }
        cap *= 2u;
    }
    uint8_t *p = (uint8_t *)realloc(g_arena, cap);
    if (!p) {
        return 0;
    }
    g_arena = p;
    g_arena_cap = cap;
    return 1;
}

int mod_add_patch(int index, uint32_t offset, const uint8_t *data,
                  uint32_t length) {
    if (index < 0 || index >= g_mod_count) {
        return -1;
    }
    Mod *m = &g_mods[index];
    if (m->patch_count >= MOD_MAX_PATCHES) {
        return -1;
    }
    if (length == 0 || !data) {
        return 0;
    }
    offset = to_rom_offset(offset);

    /* El tamano de la ROM es el limite real y se chequea ACA, al cargar,
     * no al aplicar. Un offset de mas en un parche hecho para otra
     * version del juego tiene que dar un error que se lea al arrancar,
     * no una escritura silenciosamente descartada mas tarde. */
    uint32_t rom_size = bus_rom_size();
    if (rom_size == 0) {
        return 0;
    }
    if (offset > rom_size || length > rom_size - offset) {
        return 0;
    }
    if (!arena_reserve(length)) {
        return 0;
    }
    memcpy(&g_arena[g_arena_used], data, (size_t)length);

    ModPatch *p = &m->patches[m->patch_count++];
    p->offset = offset;
    p->length = length;
    p->data_at = g_arena_used;
    p->from_file = (uint8_t)(g_reading_from_file ? 1 : 0);
    g_arena_used += length;
    m->bytes_total += length;
    return 1;
}

long mod_apply_all(void) {
    if (bus_rom_size() == 0) {
        return -1;
    }
    long written = 0;
    int mods_applied = 0;
    g_last_code_bytes = 0;
    for (int i = 0; i < g_mod_count; i++) {
        const Mod *m = &g_mods[i];
        if (!m->enabled || m->patch_count == 0) {
            continue;
        }
        uint32_t code_bytes = 0;
        for (int j = 0; j < m->patch_count; j++) {
            const ModPatch *p = &m->patches[j];
            if (!bus_rom_write(p->offset, &g_arena[p->data_at], p->length)) {
                fprintf(stderr, "mod: \"%s\": el parche en %#09lx (%lu bytes) "
                                "se sale de la ROM, no se aplico\n",
                        m->name, (unsigned long)(ROM_BASE + p->offset),
                        (unsigned long)p->length);
                continue;
            }
            written += (long)p->length;
            code_bytes += mod_code_overlap(p->offset, p->length);
        }
        mods_applied++;
        g_last_code_bytes += code_bytes;
        if (code_bytes > 0) {
            /* El aviso que justifica que exista mod_set_code_ranges().
             * Ver la explicacion larga en mod.h: un parche sobre codigo
             * se aplica sin error y no hace NADA, y sin este mensaje el
             * sintoma es "mi mod no funciona y no se por que". */
            fprintf(stderr,
                    "mod: AVISO \"%s\": %lu de sus %lu bytes caen sobre codigo\n"
                    "     que el recompilador ya tradujo a C. Esos bytes no se\n"
                    "     leen en tiempo de ejecucion, asi que ese cambio NO va\n"
                    "     a tener ningun efecto (no es un error del parche: es\n"
                    "     que esto es una recompilacion, no un emulador).\n"
                    "     Los mods de DATOS (graficos, paletas, tablas) si\n"
                    "     funcionan.\n",
                    m->name, (unsigned long)code_bytes,
                    (unsigned long)m->bytes_total);
        }
    }
    g_applied = 1;
    if (mods_applied > 0) {
        fprintf(stderr, "mod: %d mod(s) aplicado(s), %ld bytes de ROM "
                        "cambiados\n", mods_applied, written);
    }
    return written;
}

int mod_applied(void) {
    return g_applied;
}

uint32_t mod_last_code_bytes(void) {
    return g_last_code_bytes;
}

/* ------------------------------------------------------------------ */
/* Lectura de archivos                                                 */
/* ------------------------------------------------------------------ */
static char *trim(char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') { s++; }
    char *end = s + strlen(s);
    while (end > s) {
        char c = end[-1];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') { break; }
        end--;
    }
    *end = 0;
    return s;
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return -1;
}

/* Lee una direccion/offset en hexadecimal, con o sin `0x`. Devuelve 1 si
 * todo el texto era hexadecimal valido. */
static int parse_hex_u32(const char *s, uint32_t *out) {
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; }
    if (!*s) { return 0; }
    uint32_t v = 0;
    for (; *s; s++) {
        int d = hex_digit(*s);
        if (d < 0) { return 0; }
        if (v > (UINT32_C(0xFFFFFFFF) >> 4)) { return 0; }  /* desborde */
        v = (v << 4) | (uint32_t)d;
    }
    *out = v;
    return 1;
}

/* Convierte una tira de hexadecimal (con espacios opcionales) a bytes.
 * Devuelve la cantidad de bytes, o -1 si hay un caracter invalido o una
 * cantidad impar de digitos. */
static int parse_hex_bytes(const char *s, uint8_t *out, int out_max) {
    int n = 0;
    int have = 0;
    uint8_t acc = 0;
    for (; *s; s++) {
        if (*s == ' ' || *s == '\t' || *s == '_' || *s == ',') { continue; }
        int d = hex_digit(*s);
        if (d < 0) { return -1; }
        acc = (uint8_t)((acc << 4) | (uint8_t)d);
        if (++have == 2) {
            if (n >= out_max) { return -1; }
            out[n++] = acc;
            acc = 0;
            have = 0;
        }
    }
    if (have != 0) { return -1; }   /* cantidad impar de digitos */
    return n;
}

/* Arma la ruta de un archivo referido desde `list_path`, relativa a SU
 * directorio. Si `name` ya es absoluta se deja como esta. */
static void sibling_path(char *out, size_t out_size, const char *list_path,
                         const char *name) {
    int absoluta = (name[0] == '/' || name[0] == '\\' ||
                    (name[0] && name[1] == ':'));
    if (absoluta || !list_path) {
        snprintf(out, out_size, "%s", name);
        return;
    }
    const char *slash = strrchr(list_path, '/');
    const char *back = strrchr(list_path, '\\');
    const char *sep = slash;
    if (!sep || (back && back > sep)) { sep = back; }
    if (!sep) {
        snprintf(out, out_size, "%s", name);
        return;
    }
    size_t dir_len = (size_t)(sep - list_path) + 1;   /* incluye el separador */
    if (dir_len >= out_size) {
        snprintf(out, out_size, "%s", name);
        return;
    }
    memcpy(out, list_path, dir_len);
    snprintf(out + dir_len, out_size - dir_len, "%s", name);
}

static int load_text(const char *path, int *current);
static int load_ips(const char *path, int *current);

/* Elige el formato por la extension. `*current` es el mod al que se le
 * agregan los parches: -1 si todavia no hay ninguno abierto (los dos
 * formatos lo pueden abrir, y un .ips referido desde una lista hereda el
 * mod de la lista en vez de crear otro). */
static int load_any(const char *path, int *current) {
    size_t n = strlen(path);
    if (n >= 4) {
        const char *ext = path + n - 4;
        if ((ext[0] == '.') &&
            (ext[1] == 'i' || ext[1] == 'I') &&
            (ext[2] == 'p' || ext[2] == 'P') &&
            (ext[3] == 's' || ext[3] == 'S')) {
            return load_ips(path, current);
        }
    }
    return load_text(path, current);
}

#define MOD_LINE_MAX  (64 * 1024)   /* un parche inline de hasta ~32 KB */

static int load_text(const char *path, int *current) {
    FILE *f = fopen(path, "r");
    if (!f) {
        return 0;   /* no existe: no es error */
    }
    char *line = (char *)malloc(MOD_LINE_MAX);
    uint8_t *bytes = (uint8_t *)malloc(MOD_LINE_MAX / 2);
    if (!line || !bytes) {
        free(line); free(bytes); fclose(f);
        fprintf(stderr, "mod: sin memoria para leer %s\n", path);
        return -1;
    }
    int leidos = 0;
    int lineno = 0;
    while (fgets(line, MOD_LINE_MAX, f)) {
        lineno++;
        char *s = trim(line);
        if (!*s || *s == '#' || *s == ';') { continue; }

        if (*s == '[') {
            char *close = strchr(s, ']');
            if (!close) {
                fprintf(stderr, "mod: %s:%d: falta el ] del nombre\n",
                        path, lineno);
                continue;
            }
            *close = 0;
            int idx = mod_add(trim(s + 1), 1);
            if (idx < 0) {
                fprintf(stderr, "mod: %s:%d: no caben mas de %d mods\n",
                        path, lineno, MOD_MAX);
                continue;
            }
            *current = idx;
            leidos++;
            continue;
        }

        char *eq = strchr(s, '=');
        if (!eq) {
            fprintf(stderr, "mod: %s:%d: se ignora (no es [nombre] ni "
                            "clave = valor): %s\n", path, lineno, s);
            continue;
        }
        *eq = 0;
        char *key = trim(s);
        char *val = trim(eq + 1);

        if (*current < 0) {
            /* Un parche sin [nombre] delante no se descarta: se le abre un
             * mod con el nombre del archivo. Un .txt de una sola linea es
             * el caso mas comun al probar algo, y obligar a poner un
             * encabezado seria pura ceremonia. */
            int idx = mod_add(path, 1);
            if (idx < 0) { continue; }
            *current = idx;
            leidos++;
        }

        if (strcmp(key, "activo") == 0 || strcmp(key, "enabled") == 0) {
            mod_set_enabled(*current, atoi(val) != 0);
            continue;
        }
        if (strcmp(key, "parche") == 0 || strcmp(key, "patch") == 0) {
            char hijo[1024];
            sibling_path(hijo, sizeof(hijo), path, val);
            int antes = mod_at(*current) ? mod_at(*current)->patch_count : 0;
            int anidado = g_reading_from_file;
            g_reading_from_file = 1;
            int r = load_any(hijo, current);
            g_reading_from_file = anidado;
            int ahora = mod_at(*current) ? mod_at(*current)->patch_count : 0;
            if (ahora > antes && *current >= 0) {
                Mod *m = &g_mods[*current];
                if (m->source_count < MOD_MAX_SOURCES) {
                    snprintf(m->sources[m->source_count++], MOD_SOURCE_MAX,
                             "%s", val);
                } else {
                    fprintf(stderr, "mod: %s:%d: \"%s\" ya referencia %d "
                                    "archivos de parche; este se aplica pero "
                                    "no se va a conservar al guardar\n",
                            path, lineno, m->name, MOD_MAX_SOURCES);
                }
            }
            if (r < 0) {
                fprintf(stderr, "mod: %s:%d: no se pudo leer el parche %s\n",
                        path, lineno, hijo);
            } else if (ahora == antes) {
                fprintf(stderr, "mod: %s:%d: el parche %s no aporto ningun "
                                "byte (existe?)\n", path, lineno, hijo);
            }
            continue;
        }

        uint32_t addr = 0;
        if (!parse_hex_u32(key, &addr)) {
            fprintf(stderr, "mod: %s:%d: clave desconocida y no es una "
                            "direccion hexadecimal: %s\n", path, lineno, key);
            continue;
        }
        int n = parse_hex_bytes(val, bytes, MOD_LINE_MAX / 2);
        if (n <= 0) {
            fprintf(stderr, "mod: %s:%d: los bytes de %s no son hexadecimal "
                            "valido (hace falta una cantidad par de "
                            "digitos)\n", path, lineno, key);
            continue;
        }
        int r = mod_add_patch(*current, addr, bytes, (uint32_t)n);
        if (r <= 0) {
            fprintf(stderr, "mod: %s:%d: no se pudo agregar el parche en %s "
                            "(%d bytes): %s\n", path, lineno, key, n,
                    (r == 0) ? "se sale de la ROM" : "no caben mas parches");
        }
    }
    free(line);
    free(bytes);
    fclose(f);
    return leidos;
}

/* ------------------------------------------------------------------ */
/* IPS                                                                 */
/* ------------------------------------------------------------------ */
/* Estructura del formato: "PATCH", despues cero o mas trozos, despues
 * "EOF".
 *
 *   offset  3 bytes big-endian
 *   largo   2 bytes big-endian
 *     largo != 0: siguen `largo` bytes literales
 *     largo == 0: siguen 2 bytes de repeticiones + 1 byte a repetir (RLE)
 *
 * Big-endian y 3 bytes de offset: eso limita un IPS a 16 MB, que es
 * justo el tamano de esta ROM. Alcanza, pero por eso se chequea el fin de
 * archivo en cada paso en vez de confiar en el "EOF" final: un IPS
 * truncado es comun (descarga a medias) y tiene que dar un error que se
 * entienda, no leer basura. */
static int read_be(FILE *f, int nbytes, uint32_t *out) {
    uint32_t v = 0;
    for (int i = 0; i < nbytes; i++) {
        int c = fgetc(f);
        if (c == EOF) { return 0; }
        v = (v << 8) | (uint32_t)(unsigned char)c;
    }
    *out = v;
    return 1;
}

static int load_ips(const char *path, int *current) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return 0;
    }
    char magic[5];
    if (fread(magic, 1, 5, f) != 5 || memcmp(magic, "PATCH", 5) != 0) {
        fprintf(stderr, "mod: %s no empieza con \"PATCH\": no es un IPS\n",
                path);
        fclose(f);
        return -1;
    }
    int leidos = 0;
    if (*current < 0) {
        int idx = mod_add(path, 1);
        if (idx < 0) {
            fprintf(stderr, "mod: no caben mas de %d mods\n", MOD_MAX);
            fclose(f);
            return -1;
        }
        *current = idx;
        leidos = 1;
    }

    uint8_t *buf = (uint8_t *)malloc(0x10000);
    if (!buf) {
        fclose(f);
        fprintf(stderr, "mod: sin memoria para leer %s\n", path);
        return -1;
    }
    int trozos = 0;
    for (;;) {
        /* El centinela "EOF" ocupa el lugar de un offset de 3 bytes. */
        char tag[3];
        size_t got = fread(tag, 1, 3, f);
        if (got != 3) {
            fprintf(stderr, "mod: %s: se corta antes del \"EOF\" "
                            "(archivo truncado), %d trozo(s) leido(s)\n",
                    path, trozos);
            break;
        }
        if (memcmp(tag, "EOF", 3) == 0) {
            /* Puede seguir un truncado extendido de 3 bytes. Ver mod.h:
             * cambiar el tamano de la ROM no significa nada aca. */
            uint32_t trunc = 0;
            if (read_be(f, 3, &trunc)) {
                fprintf(stderr, "mod: %s: trae un truncado extendido a %lu "
                                "bytes; se ignora (el tamano de la ROM no se "
                                "puede cambiar en una recompilacion)\n",
                        path, (unsigned long)trunc);
            }
            break;
        }
        uint32_t offset = ((uint32_t)(unsigned char)tag[0] << 16) |
                          ((uint32_t)(unsigned char)tag[1] << 8) |
                          (uint32_t)(unsigned char)tag[2];
        uint32_t length = 0;
        if (!read_be(f, 2, &length)) {
            fprintf(stderr, "mod: %s: trozo truncado en el largo\n", path);
            break;
        }
        uint32_t n = 0;
        if (length == 0) {
            uint32_t runs = 0;
            if (!read_be(f, 2, &runs)) {
                fprintf(stderr, "mod: %s: trozo RLE truncado\n", path);
                break;
            }
            int c = fgetc(f);
            if (c == EOF) {
                fprintf(stderr, "mod: %s: trozo RLE sin el byte a "
                                "repetir\n", path);
                break;
            }
            if (runs == 0) {
                fprintf(stderr, "mod: %s: trozo RLE de largo 0 en %#09lx, se "
                                "ignora\n", path,
                        (unsigned long)(ROM_BASE + offset));
                continue;
            }
            memset(buf, (unsigned char)c, (size_t)runs);
            n = runs;
        } else {
            if (fread(buf, 1, (size_t)length, f) != (size_t)length) {
                fprintf(stderr, "mod: %s: trozo truncado en los datos "
                                "(%lu bytes esperados en %#09lx)\n", path,
                        (unsigned long)length,
                        (unsigned long)(ROM_BASE + offset));
                break;
            }
            n = length;
        }
        int r = mod_add_patch(*current, offset, buf, n);
        if (r <= 0) {
            fprintf(stderr, "mod: %s: no se pudo agregar el trozo de %lu "
                            "bytes en %#09lx: %s\n", path, (unsigned long)n,
                    (unsigned long)(ROM_BASE + offset),
                    (r == 0) ? "se sale de la ROM" : "no caben mas trozos");
        } else {
            trozos++;
        }
    }
    free(buf);
    fclose(f);
    return leidos;
}

int mod_load_file(const char *path) {
    if (!path || !path[0]) {
        return 0;
    }
    int current = -1;
    return load_any(path, &current);
}

int mod_save_file(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "mod: no se pudo escribir %s\n", path);
        return -1;
    }
    fprintf(f, "# Lista de mods de The Sims: Bustin' Out (recomp).\n"
               "#\n"
               "# Cada [nombre] es un mod. Las lineas de abajo son suyas:\n"
               "#   activo = 0/1              si se aplica al arrancar\n"
               "#   <direccion> = <bytes>     cambio escrito aca mismo\n"
               "#   parche = archivo.ips      cambio que vive en otro archivo\n"
               "#\n"
               "# Las direcciones van en hexadecimal; vale 08eefcce y vale\n"
               "# eefcce (es el mismo lugar).\n"
               "#\n"
               "# OJO: solo se pueden cambiar DATOS (graficos, paletas,\n"
               "# tablas). El codigo del juego ya esta compilado dentro del\n"
               "# ejecutable y parcharlo no hace nada; si un parche cae ahi,\n"
               "# el juego avisa al arrancar.\n");
    for (int i = 0; i < g_mod_count; i++) {
        const Mod *m = &g_mods[i];
        fprintf(f, "\n[%s]\nactivo = %d\n", m->name, m->enabled);
        for (int k = 0; k < m->source_count; k++) {
            fprintf(f, "parche = %s\n", m->sources[k]);
        }
        for (int j = 0; j < m->patch_count; j++) {
            const ModPatch *p = &m->patches[j];
            /* Los trozos que vinieron de un archivo ya quedaron
             * representados por su linea `parche = ...` de arriba.
             * Volcarlos TAMBIEN como bytes los aplicaria dos veces al
             * releer, y para un .ips de graficos serian megabytes de
             * hexadecimal en un archivo que se supone editable a mano. */
            if (p->from_file) { continue; }
            fprintf(f, "%08lx =", (unsigned long)(ROM_BASE + p->offset));
            for (uint32_t k = 0; k < p->length; k++) {
                fprintf(f, " %02X", g_arena[p->data_at + k]);
            }
            fprintf(f, "\n");
        }
    }
    fclose(f);
    return 1;
}
