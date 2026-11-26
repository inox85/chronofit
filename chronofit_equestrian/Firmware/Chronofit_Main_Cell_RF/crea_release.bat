@echo off
setlocal ENABLEDELAYEDEXPANSION

REM ============================================================================
REM  Crea i due file da mandare al cliente: release\fw.bin e release\fs.bin
REM
REM  - fw.bin: il firmware GIA' COMPILATO (non compila). Prende il piu' recente tra
REM      build\esp32.esp32.esp32\Chronofit_Main_Cell_RF.ino.bin   (Arduino IDE / VS Code)
REM      build\Chronofit_Main_Cell_RF.ino.bin                     (arduino-cli, build_main_cell_rf.bat)
REM  - fs.bin: il filesystem (UI web) generato dalla cartella data\ (comprime i .gz
REM      con compress_assets.py e crea l'immagine LittleFS con mklittlefs).
REM
REM  Prima compila il firmware (Verifica/Compila dall'IDE), poi lancia questo file.
REM  Uso:  crea_release.bat            -> scrive in release\
REM        crea_release.bat cartella   -> scrive in un'altra cartella
REM  Variabile NOPAUSE=1 per non aspettare un tasto alla fine.
REM
REM  Caricamento sul dispositivo (cliente): fw.bin da /update, fs.bin da /updatefs
REM  (oppure fs.bin a 0x290000 con esptool).
REM ============================================================================

cd /d "%~dp0"
chcp 65001 >nul
set PYTHONIOENCODING=utf-8

set SKETCH=Chronofit_Main_Cell_RF
set RELEASE=release
if not "%~1"=="" set RELEASE=%~1
REM Partizione app dello schema "Default 4MB with spiffs": 0x140000 byte
set /a APP_MAX=1310720

echo ================================================
echo  1/4  Firmware compilato
echo ================================================
set FW_SRC=
for /f "usebackq delims=" %%F in (`powershell -NoProfile -Command "Get-ChildItem -Path 'build\esp32.esp32.esp32\%SKETCH%.ino.bin','build\%SKETCH%.ino.bin' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName"`) do set "FW_SRC=%%F"
if not defined FW_SRC (
    echo ERRORE: non trovo %SKETCH%.ino.bin in build\esp32.esp32.esp32 ne' in build\
    echo        Compila prima il firmware dall'Arduino IDE ^(Verifica/Compila^).
    goto :fail
)
echo Uso: %FW_SRC%
for %%A in ("%FW_SRC%") do (
    set FW_SIZE=%%~zA
    echo Data file: %%~tA
)
if !FW_SIZE! GTR %APP_MAX% (
    echo ERRORE: il firmware ^(!FW_SIZE! byte^) supera la partizione app ^(%APP_MAX% byte^)
    goto :fail
)

REM Versione dichiarata in Params.h, e controllo che sia dentro al .bin
set FW_VER=
for /f "tokens=3 delims= " %%V in ('findstr /b /c:"#define FW_VERSION" Params.h') do set "FW_VER=%%~V"
if not defined FW_VER (
    echo ATTENZIONE: non riesco a leggere FW_VERSION da Params.h
) else (
    findstr /c:"!FW_VER!" "%FW_SRC%" >nul 2>&1
    if errorlevel 1 (
        echo.
        echo ERRORE: la versione !FW_VER! di Params.h NON e' nel firmware compilato.
        echo         Il .bin e' vecchio: ricompila e rilancia.
        goto :fail
    )
    echo Versione nel firmware: !FW_VER!
)

REM Avvisa se qualche sorgente e' piu' recente del .bin
powershell -NoProfile -Command "$n = Get-ChildItem *.cpp,*.h,*.ino | Sort-Object LastWriteTime -Descending | Select-Object -First 1; if ($n.LastWriteTime -gt (Get-Item $env:FW_SRC).LastWriteTime) { Write-Host ('ATTENZIONE: ' + $n.Name + ' e'' piu'' recente del firmware compilato: ricompila.'); exit 3 }"
if errorlevel 3 (
    echo.
    set /p CONT="Continuare lo stesso? (S/N) "
    if /i not "!CONT!"=="S" goto :fail
)

echo.
echo ================================================
echo  2/4  Compressione UI ^(.gz^)
echo ================================================
python compress_assets.py
if errorlevel 1 (
    echo ERRORE: compress_assets.py fallito
    goto :fail
)

if not exist "%RELEASE%" mkdir "%RELEASE%"

echo.
echo ================================================
echo  3/4  Filesystem ^(fs.bin^)
echo ================================================
python load_on_littlefs.py --no-flash --out "%RELEASE%\fs.bin"
if errorlevel 1 (
    echo ERRORE: generazione fs.bin fallita
    goto :fail
)

echo.
echo ================================================
echo  4/4  Copia del firmware ^(fw.bin^)
echo ================================================
copy /Y "%FW_SRC%" "%RELEASE%\fw.bin" >nul
if errorlevel 1 (
    echo ERRORE: copia di fw.bin fallita
    goto :fail
)

echo.
echo ================================================
echo  PRONTO - da mandare al cliente
echo ================================================
for %%A in ("%RELEASE%\fw.bin" "%RELEASE%\fs.bin") do echo   %%~fA   ^(%%~zA byte, %%~tA^)
if defined FW_VER echo   Versione firmware: %FW_VER%
echo.
echo   fw.bin  -^> aggiornamento firmware  ^(/update^)
echo   fs.bin  -^> aggiornamento filesystem ^(/updatefs^)
echo.
if not defined NOPAUSE pause
exit /b 0

:fail
echo.
echo *** RELEASE NON CREATA ***
if not defined NOPAUSE pause
exit /b 1
