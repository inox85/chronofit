#include "cells.h"
#include "globals.h"
#include "params.h"
#include "local_inputs.h"
#include <WiFi.h>
#include <ArduinoJson.h>
#include <IPAddress.h>
#include <LittleFS.h>

static const char *CELLS_FILE = "/cells.json";

struct CellSlot {
  bool     used;
  bool     seen;           // sentita almeno una volta da quando la Main è accesa
  bool     connected;
  bool     conflict;
  bool     hasEvent;
  bool     inputActive;    // fascio interrotto all'ultimo battito
  uint8_t  line;
  uint8_t  rssiBucket;
  int8_t   rssi;           // 0 = sconosciuto
  uint8_t  pending;        // eventi in coda sulla cella
  uint8_t  pendingCmd;     // comando da consegnare al prossimo battito
  uint8_t  buzzer;
  uint32_t lastSeq;        // deduplica dei passaggi
  uint32_t rttUs;
  uint32_t ip;
  uint32_t lastSeenMs;
  uint32_t lastEventMs;
  uint32_t events;
  char     id[13];         // seriale della scheda (12 cifre esadecimali)
  char     fw[9];
};

static CellSlot s_cells[CELLS_MAX];
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static bool s_dirty = false;
static volatile bool s_saveNeeded = false;
static volatile uint32_t s_pairUntilMs = 0;   // 0 = abbinamento chiuso
static volatile uint32_t s_lastRxMs = 0;

// Livello segnale 0..4 (0 = sconosciuto): le stesse soglie delle barre
// mostrate dalla UI (cellSignalLevel() in script.js), così il push WebSocket
// parte esattamente quando cambia il numero di barre piene.
static uint8_t bucketOf(int rssi) {
  if (rssi == 0) return 0;
  if (rssi >= -55) return 4;
  if (rssi >= -65) return 3;
  if (rssi >= -75) return 2;
  return 1;
}

// Da chiamare con s_mux preso.
static CellSlot *findById(const char *id) {
  for (int i = 0; i < CELLS_MAX; i++)
    if (s_cells[i].used && strncmp(s_cells[i].id, id, sizeof(s_cells[i].id) - 1) == 0) return &s_cells[i];
  return nullptr;
}

static CellSlot *allocSlot() {
  for (int i = 0; i < CELLS_MAX; i++)
    if (!s_cells[i].used) return &s_cells[i];
  return nullptr;
}

// Prima linea 1..4 non usata da ingressi locali o da altre celle abbinate.
static uint8_t firstFreeLine() {
  bool used[5] = {false, false, false, false, false};
  int bl = localBarrierLine(), pl = localPadLine();
  if (bl >= 1 && bl <= 4) used[bl] = true;
  if (pl >= 1 && pl <= 4) used[pl] = true;
  for (int i = 0; i < CELLS_MAX; i++)
    if (s_cells[i].used && s_cells[i].line >= 1 && s_cells[i].line <= 4) used[s_cells[i].line] = true;
  for (uint8_t l = 1; l <= 4; l++) if (!used[l]) return l;
  return 1;
}

// Lockout di una cella = Ritardo della linea a cui è assegnata (lo stesso degli
// ingressi locali). La cella accetta al massimo 60 s; senza linea non invia
// passaggi e il valore non conta.
static uint16_t lineLockoutMs(uint8_t line) {
  if (line < 1 || line > 4) return CELL_DEFAULT_LOCKOUT_MS;
  return (uint16_t)min(delays[line - 1], 60000UL);
}

static void fillConfig(const CellSlot &c, CellSyncCfg &cfg) {
  cfg.line = c.line;
  cfg.lockoutMs = lineLockoutMs(c.line);
  cfg.buzzer = c.buzzer;
  cfg.cmd = c.pendingCmd;
}

// ── Persistenza ─────────────────────────────────────────────────────────────

void cellsBegin() {
  File f = LittleFS.open(CELLS_FILE, "r");
  if (!f) return;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    Serial.printf("[cells] %s non valido: %s\n", CELLS_FILE, err.c_str());
    return;
  }
  portENTER_CRITICAL(&s_mux);
  for (JsonObject o : doc["cells"].as<JsonArray>()) {
    const char *id = o["id"] | "";
    if (!id[0] || findById(id)) continue;
    CellSlot *c = allocSlot();
    if (!c) break;
    memset(c, 0, sizeof(CellSlot));
    c->used = true;
    strlcpy(c->id, id, sizeof(c->id));
    c->line = (uint8_t)constrain((int)(o["line"] | 1), 0, 4);
    c->buzzer = (o["buzzer"] | 1) ? 1 : 0;
    strlcpy(c->fw, o["fw"] | "", sizeof(c->fw));
  }
  s_dirty = true;
  portEXIT_CRITICAL(&s_mux);
}

void cellsSaveIfNeeded() {
  if (!s_saveNeeded) return;
  s_saveNeeded = false;

  CellSlot snap[CELLS_MAX];
  portENTER_CRITICAL(&s_mux);
  memcpy(snap, s_cells, sizeof(snap));
  portEXIT_CRITICAL(&s_mux);

  JsonDocument doc;
  JsonArray arr = doc["cells"].to<JsonArray>();
  for (const CellSlot &c : snap) {
    if (!c.used) continue;
    JsonObject o = arr.add<JsonObject>();
    o["id"] = c.id;
    o["line"] = c.line;
    o["buzzer"] = c.buzzer;
    o["fw"] = c.fw;
  }
  File f = LittleFS.open(CELLS_FILE, "w");
  if (!f) {
    Serial.println("[cells] impossibile salvare gli abbinamenti");
    return;
  }
  serializeJson(doc, f);
  f.close();
}

// ── Dalle Cell ──────────────────────────────────────────────────────────────

bool cellsSync(const char *id, int rssi, uint32_t rttUs, const char *fw, bool inputActive,
               int pending, uint32_t ip, CellSyncCfg &cfg) {
  if (!id || !id[0]) return false;
  bool ok = false;
  bool created = false;
  const uint32_t now = millis();
  portENTER_CRITICAL(&s_mux);
  CellSlot *c = findById(id);
  if (!c && (int32_t)(s_pairUntilMs - now) > 0 && s_pairUntilMs != 0) {
    c = allocSlot();
    if (c) {
      memset(c, 0, sizeof(CellSlot));
      c->used = true;
      strlcpy(c->id, id, sizeof(c->id));
      c->line = firstFreeLine();
      c->buzzer = 1;
      created = true;
    }
  }
  if (c) {
    uint8_t bucket = bucketOf(rssi);
    if (created || !c->connected || c->rssiBucket != bucket || c->inputActive != inputActive) s_dirty = true;
    c->rssi = (int8_t)constrain(rssi, -127, 0);
    c->rssiBucket = bucket;
    c->rttUs = rttUs;
    c->inputActive = inputActive;
    c->pending = (uint8_t)constrain(pending, 0, 255);
    c->ip = ip;
    if (fw && strcmp(fw, c->fw) != 0) { strlcpy(c->fw, fw, sizeof(c->fw)); s_saveNeeded = true; }
    c->lastSeenMs = now;
    c->seen = true;
    c->connected = true;
    fillConfig(*c, cfg);
    c->pendingCmd = CELL_CMD_NONE;
    ok = true;
  }
  portEXIT_CRITICAL(&s_mux);
  if (created) s_saveNeeded = true;
  if (ok) s_lastRxMs = now;
  return ok;
}

uint8_t cellsEvent(const char *id, uint32_t seq, uint8_t &line, uint32_t ip) {
  uint8_t status;
  const uint32_t now = millis();
  portENTER_CRITICAL(&s_mux);
  CellSlot *c = id ? findById(id) : nullptr;
  if (!c) {
    status = CELL_EV_NOT_PAIRED;
  } else if (c->line < 1 || c->line > 4) {
    status = CELL_EV_NO_LINE;
  } else if (seq != 0 && seq == c->lastSeq) {
    line = c->line;
    status = CELL_EV_DUP;
  } else {
    c->lastSeq = seq;
    c->lastSeenMs = now;
    c->ip = ip;
    c->seen = true;
    if (!c->connected) s_dirty = true;
    c->connected = true;
    c->lastEventMs = now;
    c->hasEvent = true;
    c->events++;
    line = c->line;
    status = CELL_EV_OK;
  }
  portEXIT_CRITICAL(&s_mux);
  if (status == CELL_EV_OK) s_lastRxMs = now;
  return status;
}

// ── Dalla console ───────────────────────────────────────────────────────────

bool cellsConfigure(const char *id, int line, int buzzer) {
  bool ok = false;
  portENTER_CRITICAL(&s_mux);
  CellSlot *c = findById(id);
  if (c) {
    if (line >= 0 && line <= 4) c->line = (uint8_t)line;
    if (buzzer >= 0) c->buzzer = buzzer ? 1 : 0;
    s_dirty = true;
    ok = true;
  }
  portEXIT_CRITICAL(&s_mux);
  if (ok) s_saveNeeded = true;
  return ok;
}

bool cellsCommand(const char *id, uint8_t cmd) {
  bool ok = false;
  portENTER_CRITICAL(&s_mux);
  CellSlot *c = findById(id);
  if (c) {
    c->pendingCmd = cmd;
    ok = true;
  }
  portEXIT_CRITICAL(&s_mux);
  return ok;
}

bool cellsRemove(const char *id) {
  bool ok = false;
  portENTER_CRITICAL(&s_mux);
  CellSlot *c = findById(id);
  if (c) {
    // Al battito successivo la cella non è più abbinata (np=1) e lo segnala coi LED.
    memset(c, 0, sizeof(CellSlot));
    s_dirty = true;
    ok = true;
  }
  portEXIT_CRITICAL(&s_mux);
  if (ok) s_saveNeeded = true;
  return ok;
}

void cellsSetPairing(uint32_t ms) {
  s_pairUntilMs = ms ? ((millis() + ms) | 1) : 0;
  cellsMarkDirty();
}

uint32_t cellsPairingRemainingMs() {
  uint32_t until = s_pairUntilMs;
  if (until == 0) return 0;
  int32_t left = (int32_t)(until - millis());
  if (left <= 0) return 0;
  return (uint32_t)left;
}

// ── Stato ───────────────────────────────────────────────────────────────────

bool cellsPoll() {
  uint32_t now = millis();
  int bl = localBarrierLine(), pl = localPadLine();
  bool changed;
  static bool pairingWasOpen = false;
  bool pairingOpen = cellsPairingRemainingMs() > 0;
  portENTER_CRITICAL(&s_mux);
  if (pairingOpen != pairingWasOpen) { pairingWasOpen = pairingOpen; s_dirty = true; }
  for (int i = 0; i < CELLS_MAX; i++) {
    CellSlot &c = s_cells[i];
    if (c.used && c.connected && (uint32_t)(now - c.lastSeenMs) > CELL_LOST_AFTER_MS) {
      c.connected = false;
      s_dirty = true;
    }
  }
  // Conflitto = una cella connessa con la stessa linea di un'altra cella
  // connessa o di un ingresso locale della Main.
  for (int i = 0; i < CELLS_MAX; i++) {
    CellSlot &c = s_cells[i];
    bool conflict = false;
    if (c.used && c.connected && c.line >= 1) {
      if (c.line == bl || c.line == pl) conflict = true;
      for (int j = 0; j < CELLS_MAX; j++)
        if (j != i && s_cells[j].used && s_cells[j].connected && s_cells[j].line == c.line) conflict = true;
    }
    if (conflict != c.conflict) { c.conflict = conflict; s_dirty = true; }
  }
  changed = s_dirty;
  s_dirty = false;
  portEXIT_CRITICAL(&s_mux);
  return changed;
}

void cellsMarkDirty() {
  portENTER_CRITICAL(&s_mux);
  s_dirty = true;
  portEXIT_CRITICAL(&s_mux);
}

int cellsConnected() {
  int n = 0;
  portENTER_CRITICAL(&s_mux);
  for (int i = 0; i < CELLS_MAX; i++)
    if (s_cells[i].used && s_cells[i].connected) n++;
  portEXIT_CRITICAL(&s_mux);
  return n;
}

uint32_t cellsLastRxMs() { return s_lastRxMs; }

String cellsToJson() {
  CellSlot snap[CELLS_MAX];
  portENTER_CRITICAL(&s_mux);
  memcpy(snap, s_cells, sizeof(snap));
  portEXIT_CRITICAL(&s_mux);

  uint32_t now = millis();
  JsonDocument doc;
  doc["t"] = TYPE_CELLS_UPDATED;
  int connected = 0, total = 0;
  JsonArray arr = doc["cells"].to<JsonArray>();
  for (int i = 0; i < CELLS_MAX; i++) {
    const CellSlot &c = snap[i];
    if (!c.used) continue;
    total++;
    if (c.connected) connected++;
    JsonObject o = arr.add<JsonObject>();
    o["id"] = c.id;
    o["line"] = c.line;
    o["rssi"] = c.rssi;
    o["rtt"] = c.rttUs;
    o["fw"] = c.fw;
    o["ip"] = IPAddress(c.ip).toString();
    o["connected"] = c.connected;
    o["conflict"] = c.conflict;
    o["ageMs"] = c.seen ? (int64_t)(uint32_t)(now - c.lastSeenMs) : (int64_t)-1;
    o["lastEventAgeMs"] = c.hasEvent ? (int64_t)(uint32_t)(now - c.lastEventMs) : (int64_t)-1;
    o["events"] = c.events;
    o["kind"] = "WiFi";
    o["managed"] = true;   // linea e beep si decidono dalla console della Main
    o["input"] = c.inputActive;
    o["pending"] = c.pending;
    o["lockoutMs"] = lineLockoutMs(c.line);   // dal Ritardo della linea
    o["buzzer"] = c.buzzer;
  }
  doc["n"] = connected;
  doc["total"] = total;

  // Stato della WiFi della Main (al posto della radio delle versioni RF)
  JsonObject radio = doc["radio"].to<JsonObject>();
  radio["ok"] = true;
  radio["wifi"] = true;
  radio["id"] = chipIdStr;
  radio["channel"] = WiFi.channel();
  radio["pairingS"] = cellsPairingRemainingMs() / 1000;

  JsonObject local = doc["local"].to<JsonObject>();
  local["barrierLine"] = localBarrierLine();
  local["padLine"] = localPadLine();
  local["padEdge"] = localPadEdge();
  local["barrier"] = localBarrierActive();
  local["pad"] = localPadActive();

  String out;
  serializeJson(doc, out);
  return out;
}
