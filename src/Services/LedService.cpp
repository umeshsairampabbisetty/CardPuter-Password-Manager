#include "LedService.h"

void LedService::setRgb(uint32_t rgb) {
    // Original K132 Stamp-S3. Register one persistent pixel for the whole app.
    static CRGB pixel[1];
    static uint32_t previous = 0xffffffffu;
    if (rgb == previous) return;
    if (previous == 0xffffffffu) FastLED.addLeds<WS2812, LED_PIN, GRB>(pixel, 1);
    previous = rgb;
    pixel[0] = CRGB(uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb));
    FastLED.show();
}

void LedService::blink() {
    showLed();
    delay(30);
    clearLed();
}
void LedService::showLed() { setRgb(0xff4500); }
void LedService::clearLed() { setRgb(0); }
