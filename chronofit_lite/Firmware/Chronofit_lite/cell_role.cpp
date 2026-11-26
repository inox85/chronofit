#include "cell_role.h"
#include <LittleFS.h>
#include <WiFi.h>
#include "esp_timer.h"
#include "cell_config.h"
#include "cell_net.h"
#include "cell_routes.h"
#include "cell_sensor.h"
#include "cell_feedback.h"
#include "cells.h"
#include "settings.h"
#include "buzzer.h"
#include "leds.h"
#include "globals.h"

void cellRoleSetup() {
  if (!LittleFS.begin(true, "/spiffs", 20)) {
    Serial.println("Errore nel montaggio di LittleFS");
  }

  buzzerInit(PIN_BUZZER);
  ledsBegin();
  cellFeedbackSetBuzzer(readIntFromSettings("cell_buzzer", 1) != 0);
  sweepBuzz();
  ledsStartupSweep();

  cellNetBegin();
  cellRoutesBegin();
  cellSensorBegin(readIntFromSettings("cell_pin", 1), (uint32_t)readIntFromSettings("lockout_ms", 200));

  Serial.printf("Chronofit Cell pronta: AP %s\n", cellApSsid().c_str());
}

void cellRoleLoop() {
  uint64_t localUs;
  while (cellSensorPop(localUs)) {
    cellFeedbackTrigger();
    // Senza linea assegnata dalla Main (non abbinata o linea 0) il passaggio non si invia.
    if (cellNetLine() >= 1) cellEnqueueEvent(localUs);
  }

  // Comando dalla console della Main
  uint8_t cmd = cellNetTakeCommand();
  if (cmd == CELL_CMD_BEEP) {
    cellFeedbackLocate();
  } else if (cmd == CELL_CMD_TEST) {
    cellFeedbackTrigger();
    if (cellNetLine() >= 1) cellEnqueueEvent((uint64_t)esp_timer_get_time());
  }

  static uint32_t lastUiMs = 0;
  if ((uint32_t)(millis() - lastUiMs) >= 100) {
    lastUiMs = millis();
    // lockout e beep decisi dalla Main (cambiano a caldo)
    cellSensorSetLockout(cellNetLockoutMs());
    cellFeedbackSetBuzzer(cellNetBuzzer());
    CellNetStatus st = cellNetStatus();
    cellFeedbackUpdate(st, cellSensorActive(), WiFi.softAPgetStationNum());
  }

  if (shouldRestart) {
    delay(500);
    ESP.restart();
  }
  delay(1);
}
