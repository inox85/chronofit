@echo off
setlocal

REM Compila Chronofit Lite (flash 16 MB, firmware unico Main/Cell), comprime la UI e genera fs.bin.
REM Usa arduino-cli.exe e mklittlefs.exe di C:\src\chronofit\Chronofit_GPS.
REM Layout flash: partitions.csv di questa cartella, la stessa di Chronofit_GPS (app0/app1
REM da 2 MB con OTA, LittleFS @0x420000 size 0xBE0000). Dall'Arduino IDE: Flash Size = 16MB e
REM Partition Scheme = "Custom" (usa partitions.csv dello sketch).
REM
REM Librerie: ESPAsyncWebServer 3.11 e AsyncTCP di C:\src\libraries (la copia 3.1.0
REM delle librerie utente non compila time_utils.cpp).

set TOOLS=..\..\..\Chronofit_GPS
set LIBS=C:\src\libraries
set FQBN=esp32:esp32:esp32:FlashSize=16M,FlashMode=dio,FlashFreq=80

echo === Compilazione firmware ===
"%TOOLS%\arduino-cli.exe" compile --fqbn %FQBN% ^
  --build-property "build.partitions=partitions" ^
  --build-property "upload.maximum_size=2097152" ^
  --library %LIBS%\ESP_Async_WebServer --library %LIBS%\Async_TCP ^
  --build-path "%TEMP%\chronofit_lite_build" --output-dir build .
if errorlevel 1 ( echo ERRORE compilazione & exit /b 1 )

echo === Compressione UI ===
set PYTHONIOENCODING=utf-8
python compress_assets.py
if errorlevel 1 ( echo ERRORE compress_assets & exit /b 1 )

echo === Generazione fs.bin ===
python load_on_littlefs.py --no-flash --out build\fs.bin
if errorlevel 1 ( echo ERRORE generazione fs.bin & exit /b 1 )

if not exist release mkdir release
copy /Y build\Chronofit_lite.ino.bin         release\fw.bin
copy /Y build\Chronofit_lite.ino.merged.bin  release\merged.bin
copy /Y build\fs.bin                         release\fs.bin

echo.
echo OK: release\fw.bin (OTA /update), release\fs.bin (OTA /updatefs, oppure flash a 0x420000), release\merged.bin (primo flash a 0x0)
