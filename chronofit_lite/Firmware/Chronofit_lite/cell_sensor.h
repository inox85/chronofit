#ifndef CELL_SENSOR_H
#define CELL_SENSOR_H

#include <Arduino.h>

// Ingresso sensore (1..4 → IN1..IN4 della scheda). Attivo basso con pull-up:
// l'evento è il fronte HIGH→LOW.
void cellSensorBegin(int input, uint32_t lockoutMs);

// Il lockout lo decide la Main (Ritardo della linea) e può cambiare a caldo.
void cellSensorSetLockout(uint32_t lockoutMs);

// Lato loop(): estrae il prossimo fronte catturato dalla ISR (timestamp
// esp_timer locale, µs). Ritorna false se non ce ne sono.
bool cellSensorPop(uint64_t &localUs);

// Stato istantaneo dell'ingresso (true = LOW = fascio interrotto/attivo).
bool cellSensorActive();

// Fronti scartati dal lockout (utile per tarare il debounce).
uint32_t cellSensorLockedOutCount();

#endif
