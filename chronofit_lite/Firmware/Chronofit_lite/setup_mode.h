#ifndef SETUP_MODE_H
#define SETUP_MODE_H

// Modalità setup: la scheda appena programmata non ha ancora un ruolo. Apre una
// AP aperta "ChronofitLite_Setup_<id>" (192.168.4.1, portale captive) con una pagina
// per scegliere se è la Main o una Cell. La pagina è nel firmware (PROGMEM), così
// funziona anche prima di caricare il filesystem con la UI.
void setupModeBegin();
void setupModeLoop();

#endif
