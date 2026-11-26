#ifndef BOARD_H
#define BOARD_H

// Hardware della scheda Chronofit Lite (ESP32-WROOM-32 con flash da 16 MB, nessuna radio
// NRF24, nessuna batteria): pin ricavati dallo schematico
// Schematic/Schematic_ChronoFit-Lite_2026-11-15.pdf. Il Lite deriva dalla
// scheda GPS, ma le label non hanno sempre lo stesso significato: i pin qui sotto
// sono quelli di questo schematico, da verificare sul primo prototipo.

// Ingressi (attivi bassi). Sulla scheda ogni ingresso ha un pull-up da 10 kΩ a
// 3,3 V e un diodo di protezione; l'IN4 è condiviso col pulsante BOOT (GPIO0):
// a scheda spenta/in reset deve restare libero (se è basso all'avvio l'ESP32
// entra in modalità programmazione).
constexpr int PIN_IN1 = 26;
constexpr int PIN_IN2 = 27;
constexpr int PIN_IN3 = 25;
constexpr int PIN_IN4 = 0;

// Ingressi locali della Main (local_inputs.cpp): fotocellula e pedana.
constexpr int PIN_BARRIER = PIN_IN1;
constexpr int PIN_PAD     = PIN_IN2;

// 4 LED RGB WS2812B in catena su un solo pin dati (leds.cpp)
constexpr int PIN_LED_DATA = 12;
constexpr int NUM_LEDS     = 4;

// Buzzer a 2700 Hz pilotato da un MOSFET (HIGH = suona)
constexpr int PIN_BUZZER = 15;

// Uscite open-collector sul connettore U16 (non usate dal firmware)
constexpr int PIN_OC1 = 14;
constexpr int PIN_OC2 = 4;
constexpr int PIN_OC3 = 2;

#endif
