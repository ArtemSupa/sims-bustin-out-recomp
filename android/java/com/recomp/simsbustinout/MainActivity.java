package com.recomp.simsbustinout;

import android.os.Bundle;
import android.util.Log;

import java.io.File;

import org.libsdl.app.SDLActivity;

/**
 * La actividad de la app. Casi todo el trabajo lo hace SDLActivity (crea
 * la superficie, maneja el ciclo de vida, bombea los eventos y llama a
 * SDL_main por JNI); aca solo se resuelven las dos cosas que son de este
 * juego y no de SDL.
 *
 * 1. QUE LIBRERIAS CARGAR, y en que orden. "SDL2" tiene que ir primero:
 *    libmain.so depende de ella, y el cargador de Android no resuelve
 *    esa dependencia solo para librerias de la app.
 *
 * 2. DONDE ESTA LA ROM. En escritorio es rom/baserom.gba al lado del
 *    ejecutable. En un telefono no existe tal cosa, y la ROM no puede
 *    venir dentro de la app: es del usuario (CLAUDE.md principio 5). Se
 *    busca en el directorio privado externo de la app, que es el unico
 *    lugar donde se puede leer y escribir SIN pedir ningun permiso y que
 *    ademas adb puede escribir directo:
 *
 *        /sdcard/Android/data/com.recomp.simsbustinout/files/baserom.gba
 *
 *    Esa ruta se le pasa a sims_main() como argv[1], igual que en
 *    escritorio. Y como la configuracion, los cheats, los mods y la
 *    partida se derivan de la ruta de la ROM (ver data_dir_from_rom en
 *    sdl_platform.c), los cinco archivos caen solos en ese mismo
 *    directorio sin una sola linea de codigo especifica de Android. Esa
 *    decision de diciembre, tomada por un bug de rutas en Windows, es la
 *    que hace que esto no necesite nada.
 */
public class MainActivity extends SDLActivity {

    private static final String TAG = "sims";
    private static final String NOMBRE_ROM = "baserom.gba";

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected String[] getArguments() {
        File dir = getExternalFilesDir(null);
        if (dir == null) {
            // Sin almacenamiento externo disponible (muy raro, pero
            // posible si el medio esta desmontado). Se cae al
            // almacenamiento interno, que siempre existe.
            dir = getFilesDir();
        }
        File rom = new File(dir, NOMBRE_ROM);
        if (!rom.exists()) {
            // No se aborta: se avisa y se deja seguir, porque el
            // mensaje de "no se pudo cargar la ROM" del runtime ya dice
            // la ruta exacta y aparece en el mismo logcat. Abortar aca
            // escondería esa linea, que es justamente la que le dice a
            // quien instala la app donde tiene que copiar el archivo.
            Log.w(TAG, "No esta la ROM en " + rom.getAbsolutePath()
                     + " -- copiarla ahi con: adb push baserom.gba "
                     + rom.getAbsolutePath());
        }
        return new String[] { rom.getAbsolutePath() };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        Log.i(TAG, "MainActivity.onCreate");
        super.onCreate(savedInstanceState);
    }
}
