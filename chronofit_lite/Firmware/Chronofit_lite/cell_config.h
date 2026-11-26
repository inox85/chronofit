#ifndef CELL_CONFIG_H
#define CELL_CONFIG_H

#include <Arduino.h>
#include "board.h"
#include "Params.h"

// Ruolo Cell: fotocellula satellite WiFi della Main (stesso firmware, role.h).
// I pin sono in board.h; la versione è quella del firmware unico.
#define CELL_FW_VERSION FW_VERSION

// ── Rete ────────────────────────────────────────────────────────────────────
// Subnet della AP della cella: DEVE essere diversa da quella della Main
// (192.168.10.x) altrimenti, collegata in STA alla Main, non instrada.
#define CELL_AP_IP        192, 168, 11, 1
#define CELL_AP_GATEWAY   192, 168, 11, 1
#define CELL_AP_SUBNET    255, 255, 255, 0
constexpr int CELL_AP_CHANNEL = 6;            // = canale AP della Main
constexpr const char* CELL_DEFAULT_BASE_HOST = "192.168.10.1";

// ── Coda eventi / sync clock ────────────────────────────────────────────────
constexpr int      CELL_QUEUE_SIZE        = 32;
constexpr uint64_t CELL_EVENT_MAX_AGE_US  = 300000000ULL; // 5 min = finestra della Main
constexpr int      CELL_SYNC_SAMPLES      = 8;
constexpr uint32_t CELL_SYNC_PERIOD_MS    = 3000;
constexpr uint32_t CELL_SYNC_VALID_MS     = 15000;        // offset utilizzabile entro l'ultimo campione OK
// Un campione il cui offset differisce di più da quello stimato non è jitter: il clock
// della Main è ripartito (riavvio). Servono due campioni concordi per riazzerare la finestra.
constexpr int64_t  CELL_SYNC_JUMP_US      = 500000;
// Oltre questo RTT la precisione del sync è ridotta (LED1 a doppio lampeggio)
constexpr uint32_t CELL_SYNC_DEGRADED_US  = 20000;

#endif
