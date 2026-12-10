/* Punto de entrada en Android.
 *
 * En Android el proceso no arranca por main(): arranca por Java. La
 * actividad de SDL (`org.libsdl.app.SDLActivity`) carga las librerias
 * nativas, crea la superficie, y recien entonces llama por JNI a una
 * funcion que SDL espera encontrar con el nombre `SDL_main`.
 *
 * El renombre lo hace el propio SDL: `SDL_main.h` define `main` como
 * `SDL_main` en las plataformas que lo necesitan. Por eso este archivo
 * incluye ese header y define un `main()` normal -- despues del
 * preprocesador termina llamandose `SDL_main`, que es lo que SDL busca.
 *
 * Y por eso esta aca y no en src/main_play.c: el `#ifdef __ANDROID__`
 * que haria falta para incluir SDL_main.h solo de un lado vive en
 * src/platform/, que es donde CLAUDE.md (principio 4) dice que tiene que
 * vivir todo lo que depende del sistema. main_play.c expone
 * `sims_main()` y no sabe en que plataforma corre.
 *
 * LA RUTA DE LA ROM. En un telefono no hay un `rom/baserom.gba` al lado
 * del ejecutable, y la app no puede traer la ROM adentro (es del
 * usuario, CLAUDE.md principio 5). La actividad Java le pasa la ruta por
 * argumentos, apuntando al directorio privado de la app
 * (`getExternalFilesDir`), que es donde se puede dejar el archivo sin
 * pedir ningun permiso de almacenamiento. Si no viene ningun argumento
 * se usa esa misma convencion como valor por defecto, para que un
 * arranque sin configurar diga algo util en el log en vez de fallar
 * buscando una ruta de escritorio.
 */
#include <SDL_main.h>

#include <android/log.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

extern int sims_main(int argc, char **argv);

/* ------------------------------------------------------------------ */
/* stdout/stderr -> logcat                                             */
/* ------------------------------------------------------------------ */
/* En Android, stdout y stderr de un proceso de app van A LA NADA: nadie
 * los lee y no aparecen en ningun lado. Todo el runtime diagnostica con
 * fprintf(stderr, ...) -- las rutas de configuracion, los avisos del
 * motor de mods, "esta direccion no esta lifteada", los tres bugs de
 * audio que costaron una sesion entera. Sin esto, el primer arranque en
 * un telefono que falle seria una pantalla negra sin una sola pista, y
 * habria que inventar otra forma de averiguar por que.
 *
 * El arreglo estandar: se reemplazan los dos descriptores por el extremo
 * de escritura de un pipe y un hilo lee el otro extremo linea por linea
 * y la manda a logcat. Asi `adb logcat -s sims` muestra exactamente lo
 * mismo que la consola en escritorio, sin tocar una sola linea del
 * runtime. */
#define LOG_TAG "sims"

static void *bomba_de_log(void *arg) {
    int fd = *(int *)arg;
    char linea[512];
    size_t usado = 0;
    for (;;) {
        char c;
        ssize_t n = read(fd, &c, 1);
        if (n <= 0) {
            break;
        }
        if (c == '\n' || usado == sizeof(linea) - 1) {
            linea[usado] = 0;
            if (usado > 0) {
                __android_log_write(ANDROID_LOG_INFO, LOG_TAG, linea);
            }
            usado = 0;
            if (c != '\n') {
                linea[usado++] = c;
            }
        } else if (c != '\r') {
            linea[usado++] = c;
        }
    }
    return NULL;
}

static void redirigir_stdio_a_logcat(void) {
    static int fds[2];
    /* Sin buffer: si el proceso muere, lo ultimo que se imprimio es
     * justamente lo que interesa, y un buffer sin vaciar se lo come. Es
     * el mismo motivo por el que el grabador de input hace fflush por
     * fila. */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    if (pipe(fds) != 0) {
        return;
    }
    dup2(fds[1], STDOUT_FILENO);
    dup2(fds[1], STDERR_FILENO);
    pthread_t hilo;
    if (pthread_create(&hilo, NULL, bomba_de_log, &fds[0]) == 0) {
        pthread_detach(hilo);
    }
}

int main(int argc, char **argv) {
    redirigir_stdio_a_logcat();
    __android_log_write(ANDROID_LOG_INFO, LOG_TAG,
                        "arrancando el recomp de The Sims: Bustin' Out");
    for (int i = 0; i < argc; i++) {
        __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "argv[%d] = %s", i,
                            argv[i] ? argv[i] : "(null)");
    }
    return sims_main(argc, argv);
}
