#include "diagnostic.h"
#include "constants.h"
#include "params.h"
#include "globals.h"
#include <Arduino.h>

// definizione e inizializzazione
int powerSource = POWER_MODE_NONE;
unsigned long lastPowerCheck = 0;
int prevPowerSourceStatus = POWER_MODE_NONE;

// La scheda Lite non ha batteria: è sempre alimentata da USB / alimentatore.
void checkPowerSource() {
    if (millis() - lastPowerCheck > 1000) {
        lastPowerCheck = millis();
        powerSource = POWER_MODE_USB;
        if(prevPowerSourceStatus != powerSource){
            prevPowerSourceStatus = powerSource;
        }
    }
}
