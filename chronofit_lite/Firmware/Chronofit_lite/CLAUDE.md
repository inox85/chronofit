# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Contesto

`Chronofit_lite` è il firmware **unico** della scheda **Chronofit Lite** (ESP32-WROOM-32 con flash da **16 MB**, 4 LED WS2812B, buzzer, 4 ingressi, USB-C; **niente NRF24, niente batteria**, schema in `../Schematic/`). Lo stesso binario fa da **Main** (centrale con la console web) o da **Cell** (fotocellula satellite WiFi): dopo la programmazione la scheda non ha ruolo, parte in modalità setup e si sceglie cosa è. Per l'utente la Main è indistinguibile da `chronofit_equestrian/Firmware/Chronofit_Main_Cell_RF` (stessa console, sessioni, viste, discipline, branding, gara assistita di equitazione, cronometro elapsed only), con una sola differenza: **le fotocellule sono WiFi invece che radio NRF24**.

Origine del codice:
- Main = copia di `../../../chronofit_equestrian/Firmware/Chronofit_Main_Cell_RF/` senza radio (`main_radio`, `rf_protocol.h`), alimentazione e batteria (`power.*`, `battery_*`), con le celle WiFi gestite dalla Main come le RF (abbinamento, linea/beep decisi dalla console, Trova/Test/Rimuovi).
- Cell = copia di `../../../Chronofit_Cell/` (cell_net/cell_routes/cell_sensor) adattata al protocollo "gestito dalla Main".

È un fork per copia: le correzioni alle parti in comune (console, sessioni, branding, `equestrian.*`, `data/`) con `Chronofit_Main_Cell_RF` e `Chronofit_GPS` vanno riportate a mano, in entrambe le direzioni.

## Ruoli e setup

`Chronofit_lite.ino` è solo un dispatcher su `roleGet()` (NVS `dev_role`, `role.cpp`):
- `ROLE_UNSET` → `setup_mode.cpp`: AP aperta `ChronofitLite_Setup_<id>` con portale captive e una pagina (in PROGMEM, funziona anche senza filesystem) per scegliere Main o Cell; salva il ruolo e riavvia.
- `ROLE_MAIN` → `main_role.cpp` (`mainSetup()`/`mainLoop()`, ex sketch della Main RF).
- `ROLE_CELL` → `cell_role.cpp` (`cellRoleSetup()`/`cellRoleLoop()`).

Il ruolo si cambia dopo: Main → `/service.html` (non collegata alla console; route `/role`, `/roleSet?role=main|cell|unset` 🔒); Cell → pagina di configurazione della cella (192.168.11.1). `unset` riporta al setup. Non c'è un pulsante hardware per il reset del ruolo (GPIO0 è anche l'IN4: una fotocellula interrotta all'accensione lo farebbe scattare).

Simboli condivisi dai due ruoli (un solo link): `chipIdStr`, `shouldRestart` e `settings` stanno in `globals.cpp`/`settings.cpp`; `AsyncWebServer server` è della Main (routes.cpp), la Cell ha un `cellServer` statico in `cell_routes.cpp`. Non definire due volte lo stesso nome globale.

## Build

```bash
build_lite.bat
```
Compila con `..\..\..\Chronofit_GPS\arduino-cli.exe` (FQBN `esp32:esp32:esp32:FlashSize=16M,FlashMode=dio,FlashFreq=80` + `build.partitions=partitions`), poi `compress_assets.py` e `fs.bin` con `load_on_littlefs.py --no-flash`; copia `fw.bin`, `fs.bin` e `merged.bin` in `release\`. Librerie: ESPAsyncWebServer 3.11 e AsyncTCP da `C:\src\libraries` (passate con `--library`: la 3.1.0 delle librerie utente non compila `time_utils.cpp`), FastLED, ArduinoJson, Time. Dall'Arduino IDE: Flash Size 16MB, Partition Scheme Custom.

`partitions.csv` (la stessa di `Chronofit_GPS`): nvs, otadata, **app0/app1 da 2 MB** (OTA), coredump da 64 KB, **LittleFS `0x420000` da `0xBE0000`** (~11,9 MB). Il firmware con entrambi i ruoli deve restare sotto i 2 MB. La UI della Main (~1 MB di `.gz`) e quella della Cell (`cell.html` + `script_cell.js`) stanno nello **stesso** `fs.bin`: la Cell serve solo `cell.html` come pagina iniziale.

```bash
program.bat COM5
```
Scrive bootloader, partizioni, app e `fs.bin` (a `0x420000`) **senza** il merged, per non cancellare la NVS (ruolo, impostazioni, licenza). OTA: `fw.bin` da `/update`, `fs.bin` da `/updatefs` (Main e Cell).

Frontend e asset: come in `Chronofit_Main_Cell_RF` (`data/` servita da LittleFS, `compress_assets.py` rigenera i `.gz` — dopo ogni modifica di `data/` —, `node --check data/script.js`, `ui_dialogs.js` al posto di `alert`/`confirm`, `zoom_controls.js`, `column_order.js` con le celle riconosciute per classe). `api_docs.py` trasforma `API.md`/`API_public.md` in `data/api_dev.html`/`data/api.html`.

## Hardware (`board.h`)

Pin ricavati dallo schema del 2026-11-15 e **da verificare sul primo prototipo**: IN1 = GPIO26, IN2 = GPIO27, IN3 = GPIO25, IN4 = GPIO0 (con pull-up esterno da 10 kΩ e diodo), LED WS2812B ×4 su GPIO12, buzzer su GPIO15 (MOSFET, LEDC), uscite open-collector OC1/2/3 su GPIO14/4/2 (non usate). Le label dello schema derivano dalla scheda GPS (vedi `Chronofit_GPS/constants.h`, blocco VER2 commentato) ma non hanno sempre lo stesso significato. La scheda ha ancora connettori e componenti GPS/RTC/stampante/NRF24 sullo schema: il firmware non li usa.

- **Main**: ingresso locale fotocellula = IN1 e pedana = IN2 (`local_inputs.cpp`, assegnabili a una linea dalla console). IN3 e IN4 non sono usati dalla Main.
- **Cell**: un ingresso a scelta fra IN1–IN4 (NVS `cell_pin`, default IN1), dalla pagina della cella.
- **LED** (`leds.cpp`, colori fissi: LED1 verde, LED2 blu, LED3 ambra, LED4 ciano; la legenda della console li descrive solo come acceso/spento/lampeggio). Main (`updateLeds()` in `main_role.cpp`): LED1 client WiFi, LED2 ingressi locali, LED3 fotocellule (fisso = celle connesse, lento = nessuna, veloce = abbinamento aperto, spegnimento breve = pacchetto), LED4 cronometro in corso. Cell (`cell_feedback.cpp`): LED1 collegamento alla Main, LED2 sensore, LED3 consegna, LED4 telefono collegato alla AP della cella; "Trova" = lampeggio alternato + buzzer 3 s. Se cambia un comportamento, aggiorna `LED_LEGEND` in `data/script.js` e il manuale.

## Architettura (rispetto alla Main RF)

- **`cells.cpp`**: registro delle celle abbinate (max 8, `/cells.json` su LittleFS: id = seriale della scheda a 12 cifre, linea, beep, fw). La **Main decide linea, beep e lockout** (= Ritardo della linea, max 60 s) e li manda nella risposta al battito; una cella nuova si abbina solo con l'abbinamento aperto dalla console (`cellsSetPairing`, `/cellsPair`, 60 s), con la prima linea libera. Ogni cella ha un comando in attesa (`CELL_CMD_BEEP`/`TEST`), consegnato una sola volta, e la deduplica dei passaggi per `seq`. Una cella persa dopo `CELL_LOST_AFTER_MS` (10 s) resta in elenco. Il JSON di `cellsToJson()` è lo stesso della Main RF (stessi campi per la UI) più `kind:"WiFi"` e `managed:true`; `radio` descrive la WiFi della Main (`wifi:true`, canale, secondi di abbinamento rimasti). Non c'è batteria: `bat*`, `link`, `loss*`, `tx*` non vengono inviati e la UI li nasconde.
- **Protocollo WiFi Main↔Cell**: la Cell chiama `GET /clockSync?cell=<id>&rssi=&rtt=&fw=&in=&pend=` ogni 3 s (raffica iniziale da 8). La risposta è `<µs esp_timer della Main>\n<resto>`: la Cell misura l'offset dalla prima riga (`doSync()` in `cell_net.cpp`, campione a RTT minimo fra gli ultimi 8, salto di offset confermato da due campioni) e legge la seconda riga: `line=N&lock=ms&bz=0|1&cmd=N` se abbinata, `np=1` se no. I passaggi vanno con `GET /remoteCheckpoint?cell=&t=&seq=&lineNumber=`: la linea usata è quella del registro della Main (`lineNumber` della cella è ignorato); 200 `OK`/`DUP`, 400 timestamp non valido o `NO_LINE`, 403 `NOT_PAIRED` (la cella scarta il passaggio e si segna non abbinata). La Cell non invia passaggi senza linea (`cellNetLine() == 0`). Linea, lockout e beep arrivati vengono salvati in NVS (`cell_line`, `lockout_ms`, `cell_buzzer`) solo se cambiano. **Non c'è compatibilità con le vecchie Chronofit_Cell** (linea decisa dalla cella).
- **Cell → Main WiFi**: la Cell ha un'AP propria (`ChronofitCell_<id>`, `192.168.11.1`, canale 6) e si collega in STA all'AP della Main (SSID `ChronofitLite_<id>`, password = id oppure `ap_password`): SSID, password, host (`192.168.10.1`) e token si impostano dalla pagina della cella (`/cellSave`), con scansione delle reti (`/wifiScan`).
- **Main**: tutto il resto è come in `Chronofit_Main_Cell_RF` — `license.cpp` (licenza a numero di accensioni, `license_secret.h` generato da `keygen.py`, escluso da git, senza il file non compila), `equestrian.cpp` (gara assistita, NVS `eq_on`, `/eq_rounds.json`, route `/eq*`, messaggi WS 20/21), `local_inputs.cpp`, `routes.cpp`, WiFi station con `wifiLoop()` (cambi di modalità solo da `loop()`, modem sleep spento; quando la STA della Main si collega al router, la sua AP passa al canale del router e le Cell si ricollegano da sole: con router su canali alti la console avvisa), UI e manuali. Vedi la `CLAUDE.md` di `Chronofit_Main_Cell_RF` per i dettagli di licenza, equitazione, view, tastiera, discipline.
- **Cosa manca rispetto alla Main RF** (volutamente): radio NRF24, batteria/curve/stima autonomia, autoritenuta e pulsante di accensione, taratura batteria (`/batteryCal*`), potenza radio automatica, invio email (come nella RF).

## Da fare / limiti noti

- Pin e logica **mai provati su hardware**: compilato, non verificato. Prima prova da fare: setup Main + una Cell, abbinamento, passaggio di prova (Test), poi misura della precisione del clock (RTT e offset nella pagina della Cell).
- La Main usa solo IN1/IN2; IN3/IN4 potrebbero diventare altri ingressi locali (richiede di generalizzare `local_inputs.*` e la card "Ingressi della Main").
- `data/manuale.html` descrive ancora in parte la versione RF (sezioni radio/batteria): da rifinire sul prototipo.
