#ifndef LED_SERVICE_H
#define LED_SERVICE_H

#include <FastLED.h>
#include <States/GlobalState.h>

static constexpr uint8_t LED_PIN = 21; // Original K132, M5Unified 0.2.13 rgb_led

class LedService {
public:
    static void setRgb(uint32_t rgb);
    void blink();
    void showLed();
    void clearLed();


};


#endif
