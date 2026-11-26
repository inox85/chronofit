@echo off
setlocal ENABLEDELAYEDEXPANSION

REM ============================================================================
REM  Programmazione completa Chronofit Lite (flash 16 MB): applicativo + filesystem
REM  (UI web della Main e della Cell) in un solo passaggio.
REM
REM  Prima: build_lite.bat (genera build\ e release\).
REM  Uso:   program.bat COM5        (senza parametro usa la porta in CONFIG)
REM
REM  Scrive i singoli pezzi e NON il merged.bin: il merged copre tutti i 16 MB e
REM  cancellerebbe la NVS (ruolo della scheda, impostazioni, linee, licenza).
REM  Una scheda vergine parte in modalità setup: connettiti alla WiFi
REM  "ChronofitLite_Setup_xxxxxx" e scegli Main o Cell.
REM ============================================================================

REM ===================== CONFIG =====================
set PORT=COM2
set BAUD=921600
set CHIP=esp32
set SKETCH=Chronofit_lite
REM ==================================================

cd /d "%~dp0"
chcp 65001 >nul
set PYTHONIOENCODING=utf-8
if not "%~1"=="" set PORT=%~1

set BOOT=build\%SKETCH%.ino.bootloader.bin
set PART=build\%SKETCH%.ino.partitions.bin
set APP=build\%SKETCH%.ino.bin
set FS=build\fs.bin
set OTADATA=
for /d %%D in ("%LOCALAPPDATA%\Arduino15\packages\esp32\hardware\esp32\*") do (
    if exist "%%D\tools\partitions\boot_app0.bin" set OTADATA=%%D\tools\partitions\boot_app0.bin
)

for %%F in ("%BOOT%" "%PART%" "%APP%" "%FS%") do (
    if not exist %%F (
        echo ERRORE: manca %%F - lancia prima build_lite.bat
        pause
        exit /b 1
    )
)
if "%OTADATA%"=="" (
    echo ERRORE: boot_app0.bin non trovato nel core esp32
    pause
    exit /b 1
)

REM esptool: quello dell'Arduino IDE (piu' recente), altrimenti quello di Chronofit_GPS
set ESPTOOL=
for /d %%D in ("%LOCALAPPDATA%\Arduino15\packages\esp32\tools\esptool_py\*") do (
    if exist "%%D\esptool.exe" set ESPTOOL=%%D\esptool.exe
)
if "%ESPTOOL%"=="" if exist ..\..\..\Chronofit_GPS\esptool.exe set ESPTOOL=..\..\..\Chronofit_GPS\esptool.exe
if "%ESPTOOL%"=="" (
    echo ERRORE: esptool.exe non trovato
    pause
    exit /b 1
)
echo esptool: %ESPTOOL%

echo.
echo ================================================
echo  Programmazione su %PORT%
echo ================================================
"%ESPTOOL%" --chip %CHIP% --port %PORT% --baud %BAUD% --before default_reset --after hard_reset ^
    write_flash -z --flash_mode keep --flash_freq keep --flash_size keep ^
    0x1000   "%BOOT%" ^
    0x8000   "%PART%" ^
    0xe000   "%OTADATA%" ^
    0x10000  "%APP%" ^
    0x420000 "%FS%"
if errorlevel 1 (
    echo.
    echo ERRORE: programmazione fallita.
    echo Se non si aggancia, tieni premuto BOOT all'avvio oppure aumenta reset_delay in esptool.cfg
    pause
    exit /b 1
)

echo.
echo ================================================
echo  Programmazione completata con SUCCESSO
echo ================================================
pause
