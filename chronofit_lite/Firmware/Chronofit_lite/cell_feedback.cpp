#include "cell_feedback.h"
#include "cell_config.h"
#include "leds.h"
#include "buzzer.h"

constexpr uint32_t ERROR_HOLD_MS = 10000;   // quanto lampeggia LED3 dopo un errore
constexpr uint32_t LOCATE_MS     = 3000;

static volatile bool     s_buzzer = true;
static volatile uint32_t s_flashUntilMs = 0;
static volatile uint32_t s_locateUntilMs = 0;
static uint32_t s_ackUntilMs = 0;
static uint32_t s_lastDelivered = 0;
static bool     s_deliveredInit = false;

static bool active(uint32_t untilMs) {
  return untilMs != 0 && (int32_t)(untilMs - millis()) > 0;
}

void cellFeedbackBegin() {
  // buzzerInit() e ledsBegin() sono chiamate da cellRoleSetup()
}

void cellFeedbackSetBuzzer(bool enabled) { s_buzzer = enabled; }

void cellFeedbackTrigger() {
  s_flashUntilMs = (millis() + 150) | 1;
  if (s_buzzer) buzzerBeep(40, 1, 0, 3000, 128);
}

void cellFeedbackLocate() {
  s_locateUntilMs = (millis() + LOCATE_MS) | 1;
  // 15 beep da 100 ms con pausa di 100 ms = 3 s, in fase col lampeggio dei LED
  buzzerBeep(100, 15, 100, 3000, 128);
}

void cellFeedbackUpdate(const CellNetStatus &st, bool inputActive, int apClients) {
  const uint32_t now = millis();

  if (active(s_locateUntilMs)) {
    bool phase = (now % 200) < 100;
    ledSet(0, phase);
    ledSet(1, !phase);
    ledSet(2, phase);
    ledSet(3, !phase);
    ledsShow();
    return;
  }

  const bool slowBlink = (now % 1000) < 500;
  const bool fastBlink = (now % 250) < 125;
  const uint32_t ph = now % 1000;
  const bool doubleBlink = ph < 100 || (ph >= 200 && ph < 300);

  // LED1 — collegamento alla Main
  bool led1;
  if (!st.ssidConfigured)                         led1 = slowBlink;
  else if (!st.staConnected || !st.syncValid)     led1 = fastBlink;
  else if (!st.paired)                            led1 = slowBlink;
  else if (st.rttUs > CELL_SYNC_DEGRADED_US)      led1 = !doubleBlink;
  else                                            led1 = true;

  // LED2 — sensore (il lampo del passaggio inverte lo stato)
  bool led2 = inputActive;
  if (active(s_flashUntilMs)) led2 = !led2;

  // LED3 — consegna
  uint32_t delivered = st.sent + st.duplicates;
  if (!s_deliveredInit) { s_lastDelivered = delivered; s_deliveredInit = true; }
  if (delivered != s_lastDelivered) {
    s_lastDelivered = delivered;
    s_ackUntilMs = (now + 300) | 1;
  }
  bool led3;
  if (st.lastErrorAgeMs < ERROR_HOLD_MS)  led3 = fastBlink;
  else if (st.pending > 0)                led3 = true;
  else if (active(s_ackUntilMs))          led3 = true;
  else                                    led3 = false;

  // LED4 — qualcuno è collegato alla AP di configurazione
  bool led4 = apClients > 0;

  ledSet(0, led1);
  ledSet(1, led2);
  ledSet(2, led3);
  ledSet(3, led4);
  ledsShow();
}
