#ifndef ROLE_H
#define ROLE_H

#include <Arduino.h>

// Ruolo della scheda. Il firmware è unico: dopo la programmazione la scheda
// non ha ruolo e parte in modalità setup (setup_mode.cpp), dove si sceglie se è la
// Main (centrale con la console web) o una Cell (fotocellula satellite WiFi).
// Il ruolo sta in NVS (`dev_role`) e si cambia dalla pagina di setup, dalla
// console della Main (pagina di assistenza) o dalla UI della Cell.
enum DeviceRole {
  ROLE_UNSET = 0,   // scheda vergine: modalità setup
  ROLE_MAIN  = 1,
  ROLE_CELL  = 2,
};

DeviceRole roleGet();                 // letto da NVS
void       roleSet(DeviceRole role);  // salva in NVS (il cambio vale al riavvio)
const char *roleName(DeviceRole role);

// Seriale della scheda (eFuse MAC in 12 cifre esadecimali, come `sn`)
String boardSerial();

#endif
