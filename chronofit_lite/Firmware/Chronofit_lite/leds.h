#ifndef LEDS_H
#define LEDS_H

#include <Arduino.h>

// I 4 LED della scheda Lite sono WS2812B RGB in catena su un pin. Il firmware
// li usa come i LED singoli delle schede RF (acceso / spento / lampeggio, vedi la
// legenda LED della console): ogni LED ha un proprio colore fisso, così si
// riconoscono a colpo d'occhio.
//
//   LED1 verde   LED2 blu   LED3 ambra   LED4 ciano

void ledsBegin();

// Stato logico di un LED (0..3). Il colore è quello fisso del LED.
void ledSet(int index, bool on);

// Colore libero (r,g,b 0..255) per le sequenze di avvio; ledsShow() lo mostra.
void ledSetRgb(int index, uint8_t r, uint8_t g, uint8_t b);

// Invia lo stato ai LED solo se è cambiato dall'ultima volta.
void ledsShow();

// Accensione: i 4 LED si accendono uno dopo l'altro e poi si spengono.
void ledsStartupSweep();

#endif
