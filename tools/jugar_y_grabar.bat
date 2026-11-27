@echo off
REM Lanza el build jugable GRABANDO la partida, para que lo que encuentres
REM con el teclado quede como secuencia reproducible.
REM
REM Por que: la confirmacion del usuario con teclado fisico es la unica que
REM vale en este proyecto, pero hasta ahora lo que encontraba no se podia
REM reproducir -- las secuencias de input se armaban a ciegas, y navegar
REM tres pantallas de menu asi cuesta decenas de corridas. Con esto una sola
REM partida queda como repro determinista para siempre, y ademas se puede
REM alimentar IGUAL a BizHawk para comparar contra hardware real.
REM
REM Deja dos archivos en traces\:
REM   partida.csv  la secuencia de botones, frame por frame
REM   partida.log  todo lo que el runtime aviso por stderr (incluido el
REM                motivo de un crash, que con doble clic se perderia)
REM
REM Uso: doble clic, o `tools\jugar_y_grabar.bat` desde la raiz del repo.
REM Controles: flechas, Z = A, X = B, Enter = Start, Backspace = Select,
REM            A = L, S = R.

setlocal
cd /d "%~dp0\.."

if not exist "traces" mkdir "traces"
if not exist "build\sims_play.exe" (
    echo No existe build\sims_play.exe -- compilar primero con:
    echo     cmake --build build --target sims_play
    pause
    exit /b 1
)

set SIMS_RECORD_INPUT=traces\partida.csv
set RECOMP_INTERP_LOG=traces\partida_interp.log

echo Grabando en traces\partida.csv  (log en traces\partida.log)
echo.
build\sims_play.exe 2> traces\partida.log

echo.
echo Termino con codigo %ERRORLEVEL%.
echo   secuencia: traces\partida.csv
echo   log:       traces\partida.log
if exist "traces\partida_interp.log" echo   interprete: traces\partida_interp.log
echo.
pause
