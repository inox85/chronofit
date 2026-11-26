#ifndef MAIN_ROLE_H
#define MAIN_ROLE_H

// Ruolo Main: centrale del sistema, con la console web sull'AP WiFi, le
// sessioni, la gara assistita e il registro delle Cell WiFi (cells.cpp).
void mainSetup();
void mainLoop();

bool checkConnectedClient();
void handleSensorTrigger();

#endif
