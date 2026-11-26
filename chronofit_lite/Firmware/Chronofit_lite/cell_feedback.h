#ifndef CELL_FEEDBACK_H
#define CELL_FEEDBACK_H

#include <Arduino.h>
#include "cell_net.h"

// Feedback in campo della Cell: 4 LED WS2812 della scheda (leds.cpp) e buzzer.
// Stessi significati delle schede RF, mostrati nella legenda LED della console
// (LED_LEGEND.cell in script.js: se cambia qui, aggiornare anche là).
//
//   LED1 collegamento alla Main
//        acceso          = sincronizzata con la Main: tutto ok
//        doppio spegnim. = sincronizzata ma ritardo WiFi alto (precisione ridotta)
//        lampeggio veloce = WiFi della Main non raggiunta o clock non sincronizzato
//        lampeggio lento = rete non configurata o cella non abbinata
//   LED2 sensore: acceso = ingresso attivo (utile per allineare); il passaggio lo
//        inverte per 150 ms
//   LED3 consegna
//        lampeggio veloce = passaggio rifiutato o perso negli ultimi 10 s
//        acceso           = passaggi in coda, oppure appena confermato dalla Main
//        spento           = nulla da segnalare
//   LED4 WiFi di configurazione: acceso = un telefono/PC è collegato alla AP della cella
//
// "Trova" dalla console: i 4 LED lampeggiano alternati e il buzzer suona per 3 s.
void cellFeedbackBegin();
void cellFeedbackSetBuzzer(bool enabled);
void cellFeedbackTrigger();   // passaggio rilevato: lampo su LED2 e beep (se abilitato)
void cellFeedbackLocate();    // "Trova"
void cellFeedbackUpdate(const CellNetStatus &st, bool inputActive, int apClients);

#endif
