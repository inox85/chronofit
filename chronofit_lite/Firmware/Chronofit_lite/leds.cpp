#include "leds.h"
#include "board.h"
#include <FastLED.h>

static CRGB s_leds[NUM_LEDS];
static CRGB s_shown[NUM_LEDS];
static bool s_first = true;

static const CRGB kColors[NUM_LEDS] = {
  CRGB(0, 255, 0),      // LED1 verde
  CRGB(0, 60, 255),     // LED2 blu
  CRGB(255, 110, 0),    // LED3 ambra
  CRGB(0, 220, 220),    // LED4 ciano
};

void ledsBegin() {
  FastLED.addLeds<WS2812B, PIN_LED_DATA, GRB>(s_leds, NUM_LEDS);
  FastLED.setBrightness(60);
  fill_solid(s_leds, NUM_LEDS, CRGB::Black);
  FastLED.show();
  ::memcpy(s_shown, s_leds, sizeof(s_shown));
  s_first = false;
}

void ledSet(int index, bool on) {
  if (index < 0 || index >= NUM_LEDS) return;
  s_leds[index] = on ? kColors[index] : CRGB::Black;
}

void ledSetRgb(int index, uint8_t r, uint8_t g, uint8_t b) {
  if (index < 0 || index >= NUM_LEDS) return;
  s_leds[index] = CRGB(r, g, b);
}

void ledsShow() {
  if (!s_first && ::memcmp(s_leds, s_shown, sizeof(s_leds)) == 0) return;
  FastLED.show();
  ::memcpy(s_shown, s_leds, sizeof(s_shown));
  s_first = false;
}

void ledsStartupSweep() {
  for (int i = 0; i < NUM_LEDS; i++) {
    ledSet(i, true);
    ledsShow();
    delay(150);
  }
  delay(150);
  for (int i = 0; i < NUM_LEDS; i++) ledSet(i, false);
  ledsShow();
}
