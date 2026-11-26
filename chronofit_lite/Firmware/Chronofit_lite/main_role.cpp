// Chronofit Lite — ruolo Main.
//
// Stessa console operatore della Chronofit_Main_Cell_RF (sessioni, viste,
// discipline, branding, gara assistita di equitazione, AP WiFi con la UI), ma le
// fotocellule remote sono le Cell WiFi dello stesso firmware (cell_*.cpp): si
// abbinano alla Main dalla console, che ne decide linea e beep.
//
// Ingressi locali: fotocellula (IN1) e pedana (IN2), assegnabili a una linea
// (local_inputs.cpp). L'orologio è solo esp_timer, in modalità elapsed.

#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <TimeLib.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <DNSServer.h>
#include <Update.h>
#include "params.h"
#include "esp_wifi.h"
#include "routes.h"
#include "globals.h"
#include "constants.h"
#include "time_utils.h"
#include "debug.h"
#include "buzzer.h"
#include "diagnostic.h"
#include "settings.h"
#include "license.h"
#include "equestrian.h"
#include "cells.h"
#include "local_inputs.h"
#include "leds.h"
#include "main_role.h"
#include "esp_task_wdt.h"

static void configFS() {
  if (!LittleFS.begin(true, "/spiffs", 20)) {  // true = formatta se non montato!
    Serial.println("Errore nel montaggio di LittleFS");
    return;
  }
  // no-cache: dopo un aggiornamento del filesystem il browser non deve restare
  // agganciato a una versione vecchia della UI (il base usa 30 giorni di cache).
  server.serveStatic("/", LittleFS, "/").setCacheControl("no-cache");
}

void mainSetup() {
  esp_task_wdt_config_t wdt_config = {
      .timeout_ms = 30000,  // 30 secondi
      .idle_core_mask = (1 << 0) | (1 << 1),  // entrambi i core
      .trigger_panic = true
  };
  esp_task_wdt_reconfigure(&wdt_config);

  configFS();

  esp_wifi_set_max_tx_power(80);   // 80 × 0.25 dBm = 20 dBm
  esp_wifi_set_protocol(WIFI_IF_AP, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G);

  stationName       = readStringFromSettings("stationName", "");
  calibrationFactor = readDoubleFromSettings("timeCal", 1.0);

  lineDevice[0] = readStringFromSettings("lt1_1", lineDevice[0]);
  lineDevice[1] = readStringFromSettings("lt1_2", lineDevice[1]);
  lineDevice[2] = readStringFromSettings("lt1_3", lineDevice[2]);
  lineDevice[3] = readStringFromSettings("lt1_4", lineDevice[3]);

  // Nessuna sincronizzazione dell'orario: il cronometro lavora sempre in modalità
  // elapsed e parte dal primo segnale di start (la modalità salvata da firmware
  // precedenti viene ignorata).
  syncMode = MODE_ELAPSED_TIME;
  syncStatus = ELAPSED_WAITING_START;
  utcOffset = readIntFromSettings("utcOffset", 0);
  elapsedStartLine = readIntFromSettings("el_start", 0);
  if (elapsedStartLine < 0 || elapsedStartLine > 4) elapsedStartLine = 0;
  licenseBegin();   // conta l'accensione; a licenza esaurita niente passaggi
  buzzerActive = readIntFromSettings("buzzActive", 1);   // default acceso, come l'interruttore della console
  lineDelaysLoad();   // il Ritardo della linea è anche il lockout mandato alle Cell
  lineDisableAfterPass = readIntFromSettings("line_once", 0);

  Serial.println();
  Serial.print("Time cal factor: ");
  Serial.println(calibrationFactor, 10);

  buzzerInit(PIN_BUZZER);
  ledsBegin();
  sweepBuzz();
  ledsStartupSweep();

  localInputsBegin();

  sessionRowIndex = getLastSessionRowIndex();

  activateAccessPoint();
  wifiAutoConnectAtBoot();

  cellsBegin();
  equestrianBegin();   // regolamento (NVS) e turni della sessione (LittleFS)
}

// ── LED ─────────────────────────────────────────────────────────────────────
//   LED1  WiFi: acceso = almeno un client sull'AP; flash spento = traffico HTTP/WS
//   LED2  ingressi locali: acceso = fotocellula o pedana attiva
//   LED3  fotocellule WiFi: lampeggio lento = nessuna cella connessa, fisso = almeno
//         una cella connessa, spento a tratti = passaggio o battito ricevuto;
//         lampeggio veloce = abbinamento aperto
//   LED4  cronometro: acceso = tempo trascorso in corso, spento = in attesa dello start
#define IDLE_TIMEOUT 200  // ms

static void updateLeds() {
  const uint32_t now = millis();
  const bool slowBlink = (now % 1000) < 500;
  const bool fastBlink = (now % 250) < 125;

  bool wifiActivity = (now - lastRxTime) < IDLE_TIMEOUT || (now - lastTxTime) < IDLE_TIMEOUT;
  bool led1 = checkConnectedClient() && !(wifiActivity && fastBlink);

  bool led2 = localBarrierActive() || localPadActive();

  bool led3;
  if (cellsPairingRemainingMs() > 0)                  led3 = fastBlink;
  else if ((uint32_t)(now - cellsLastRxMs()) < 60)    led3 = false;   // flash su pacchetto
  else if (cellsConnected() > 0)                      led3 = true;
  else                                                led3 = slowBlink;

  bool led4 = (syncStatus == ELAPSED_TIME_STARTED);

  ledSet(0, led1);
  ledSet(1, led2);
  ledSet(2, led3);
  ledSet(3, led4);
  ledsShow();
}

void mainLoop() {
  wifiLoop();

  if(shouldRestart){
    delay(500);
    ESP.restart();
  }

  dnsServer.processNextRequest();

  if((millis() - lastClientCheck) > LAST_CLIENT_CHECK){
    lastClientCheck = millis();
    ws.cleanupClients();
    if (cellsPoll()) broadcastCells();   // fotocellule: connessa/persa/linea/segnale/abbinamenti
    cellsSaveIfNeeded();
    checkPowerSource();
  }

  PreciseTime t = getPreciseTime();
  actualSecond = t.ss;

  if(actualSecond != lastBroadCastSecond && t.ms < 100){
    lastBroadCastSecond = actualSecond;
    broadcastTime();
  }

  localInputsPoll();
  handleSensorTrigger();

  equestrianLoop();
  licenseLoop();   // conta l'accensione dopo LICENSE_COMMIT_MS di funzionamento
  updateLeds();

  delay(1);
}

bool checkConnectedClient(){
  return WiFi.softAPgetStationNum() > 0;
}

void handleSensorTrigger(){
  for (int i = 0; i < 6; i++) {
    bool triggered = false;
    bool manual = false;
    uint64_t tUs = 0;
    portENTER_CRITICAL(&isrMux);
      if (sensorTriggered[i]) {
        triggered = true;
        manual = sensorManual[i];
        tUs = sensorTime[i];
        sensorTriggered[i] = false;
        sensorManual[i] = false;
      }
    portEXIT_CRITICAL(&isrMux);

    if (triggered) {
      // Linea disabilitata: il passaggio della barriera va in sessione come riga
      // disabilitata, ma non suona e non fa partire il tempo trascorso. Il
      // passaggio manuale dalla console (tocco sul numero di linea, Start) conta
      // invece come su una linea abilitata.
      bool enabled = i >= 4 || lineEnabled[i] || manual;
      if (enabled) playBinary(i+1);
      if (syncStatus == ELAPSED_WAITING_START &&
          enabled && licenseActive() && (elapsedStartLine == 0 || elapsedStartLine == i + 1)) {   // solo la linea di start, se abilitata
        // primo segnale dopo l'avvio/reset: parte il tempo trascorso
        lastSyncTrigger = tUs;
        syncReference = lastSyncTrigger;
        handleLineSync();
      }
      checkPointRoutine(i, manual);
      if (licenseActive()) equestrianOnPassage(i + 1, tUs, enabled);
    }
  }
}
