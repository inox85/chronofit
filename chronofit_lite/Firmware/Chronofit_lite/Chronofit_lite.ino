// Chronofit Lite — firmware unico per la Main e per le fotocellule satellite WiFi.
//
// Il ruolo si sceglie dopo la programmazione (NVS `dev_role`, role.cpp):
//   - scheda vergine → modalità setup (setup_mode.cpp): un AP con una pagina per
//     scegliere Main o Cell;
//   - ROLE_MAIN → centrale con console web, sessioni e gara assistita (main_role.cpp);
//   - ROLE_CELL → fotocellula wireless che si collega alla AP della Main (cell_role.cpp).
// I tre ruoli hanno ciascuno il proprio setup()/loop(): da qui si sceglie solo quale.

#include "role.h"
#include "settings.h"
#include "main_role.h"
#include "cell_role.h"
#include "setup_mode.h"

static DeviceRole s_role = ROLE_UNSET;

void setup() {
  Serial.begin(115200);
  s_role = roleGet();
  Serial.printf("\nChronofit Lite — ruolo: %s\n", roleName(s_role));

  switch (s_role) {
    case ROLE_MAIN: mainSetup();      break;
    case ROLE_CELL: cellRoleSetup();  break;
    default:        setupModeBegin(); break;
  }
}

void loop() {
  switch (s_role) {
    case ROLE_MAIN: mainLoop();      break;
    case ROLE_CELL: cellRoleLoop();  break;
    default:        setupModeLoop(); break;
  }
}
