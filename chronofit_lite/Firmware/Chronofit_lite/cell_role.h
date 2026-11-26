#ifndef CELL_ROLE_H
#define CELL_ROLE_H

// Ruolo Cell: fotocellula wireless satellite della Main.
//
// Rileva il fronte sul proprio ingresso, lo timbra con l'esp_timer locale e lo
// invia alla Main (/remoteCheckpoint) già convertito nel clock della Main, stimato
// con /clockSync. Linea, beep e lockout li decide la Main (cells.cpp) e arrivano
// nella risposta al battito. Espone una AP propria (ChronofitCell_<id>,
// 192.168.11.1) con la UI di configurazione (data/cell.html), mentre in STA è
// collegata alla AP della Main.
void cellRoleSetup();
void cellRoleLoop();

#endif
