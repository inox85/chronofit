#ifndef CELLS_H
#define CELLS_H

#include <Arduino.h>

// Registro delle fotocellule satellite (ruolo Cell di questo stesso firmware).
//
// Le Cell sono ABBINATE alla Main: la Main decide linea, beep e lockout di ogni
// cella (salvati in /cells.json) e li manda nella risposta al battito
// (/clockSync). Una cella non abbinata riceve "np=1" e si abbina solo quando
// l'abbinamento è aperto dalla console (cellsSetPairing). Una cella abbinata resta
// in elenco anche se non si è mai fatta sentire.
//
// Una cella è "connessa" se è stata sentita negli ultimi CELL_LOST_AFTER_MS.

constexpr int      CELLS_MAX          = 8;
constexpr uint32_t CELL_LOST_AFTER_MS = 10000;
constexpr uint16_t CELL_DEFAULT_LOCKOUT_MS = 200;

// Comandi consegnati alla cella nella risposta al battito successivo.
enum CellCmd : uint8_t {
  CELL_CMD_NONE = 0,
  CELL_CMD_BEEP = 1,   // suona e lampeggia per farsi trovare
  CELL_CMD_TEST = 2,   // passaggio di prova
};

// Esito di un passaggio inviato da una cella.
enum CellEventStatus : uint8_t {
  CELL_EV_OK = 0,
  CELL_EV_DUP = 1,
  CELL_EV_NOT_PAIRED = 2,
  CELL_EV_NO_LINE = 3,
};

// Configurazione e comando che la Main restituisce a una cella abbinata.
struct CellSyncCfg {
  uint8_t  line;        // 0 = nessuna linea (la cella non invia passaggi)
  uint16_t lockoutMs;   // Ritardo della linea (max 60 s)
  uint8_t  buzzer;
  uint8_t  cmd;         // CellCmd, consegnato una sola volta
};

// Carica le celle abbinate da LittleFS (dopo il montaggio del filesystem).
void cellsBegin();

// Da loop(): salva /cells.json se l'elenco degli abbinamenti è cambiato.
void cellsSaveIfNeeded();

// ── Dalle route /clockSync e /remoteCheckpoint (task async_tcp) ─────────────
// Battito. Ritorna false se la cella non è abbinata (e l'abbinamento è chiuso);
// altrimenti compila `cfg` e consuma il comando in attesa. Con l'abbinamento
// aperto una cella nuova viene abbinata qui (prima linea libera).
bool cellsSync(const char *id, int rssi, uint32_t rttUs, const char *fw, bool inputActive,
               int pending, uint32_t ip, CellSyncCfg &cfg);

// Passaggio già validato. In `line` la linea assegnata dalla Main.
uint8_t cellsEvent(const char *id, uint32_t seq, uint8_t &line, uint32_t ip);

// ── Dalle route della console ───────────────────────────────────────────────
// `id` come in cellsToJson(). Ritornano false se la cella non esiste.
// Valori negativi = invariati.
bool cellsConfigure(const char *id, int line, int buzzer);
bool cellsCommand(const char *id, uint8_t cmd);
bool cellsRemove(const char *id);

// Apre l'abbinamento per `ms` (0 = chiudi).
void     cellsSetPairing(uint32_t ms);
uint32_t cellsPairingRemainingMs();

// Da loop() (~1 Hz): marca le celle perse e ricalcola i conflitti di linea.
// Ritorna true se è cambiato qualcosa di visibile e va fatto un broadcast.
bool cellsPoll();

// Forza un broadcast al prossimo cellsPoll() (es. cambio ingressi locali).
void cellsMarkDirty();

int      cellsConnected();     // celle connesse (LED della Main)
uint32_t cellsLastRxMs();      // istante dell'ultimo battito o passaggio (millis)

// {"t":TYPE_CELLS_UPDATED,"n":connesse,"total":note,"cells":[...],
//  "radio":{...},"local":{...}}
String cellsToJson();

#endif
