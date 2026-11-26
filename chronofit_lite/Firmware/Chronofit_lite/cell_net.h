#ifndef CELL_NET_H
#define CELL_NET_H

#include <Arduino.h>

extern String chipIdStr;

struct CellNetStatus {
  bool     ssidConfigured;  // è stato impostato un SSID del base
  bool     staConnected;
  bool     paired;          // la Main ha risposto al battito riconoscendo questa cella
  int      line;            // linea assegnata dalla Main (0 = nessuna)
  int      rssi;
  String   staIp;
  bool     syncValid;       // offset utilizzabile (campione recente)
  int64_t  offsetUs;        // base_esp_timer - local_esp_timer
  uint32_t rttUs;           // RTT del campione migliore
  uint32_t syncAgeMs;       // età del campione migliore usato
  uint32_t syncSamples;     // campioni validi in finestra
  uint32_t sent;            // eventi consegnati (OK)
  uint32_t duplicates;      // risposte DUP (consegnati ma già visti)
  uint32_t rejected;        // 400 dal base (timestamp/linea non validi)
  uint32_t dropped;         // scaduti o coda piena
  uint32_t pending;         // in coda adesso
  String   lastError;
  uint32_t lastErrorAgeMs;  // da quanto è stato impostato lastError (UINT32_MAX = mai)
};

// Avvia WiFi (AP + STA) e il task di rete (sync clock + invio eventi).
void cellNetBegin();

// Accoda un fronte (timestamp esp_timer locale, µs) da inviare al base.
void cellEnqueueEvent(uint64_t localUs);

CellNetStatus cellNetStatus();

// Configurazione decisa dalla Main, aggiornata a ogni battito (salvata in NVS).
int      cellNetLine();        // 0 = nessuna linea: la cella non invia passaggi
uint16_t cellNetLockoutMs();
bool     cellNetBuzzer();

// Comando consegnato dalla Main (CELL_CMD_* di cells.h): una sola volta, poi 0.
uint8_t cellNetTakeCommand();

// Sospende per `ms` i tentativi di riconnessione alla STA (0 = riprendi subito).
// Serve alla scansione delle reti: un WiFi.begin() in corso la fa fallire.
void cellNetPauseReconnect(uint32_t ms);

String cellApSsid();

#endif
