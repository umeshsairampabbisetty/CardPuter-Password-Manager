#pragma once
#include <stdint.h>
#include <string>

namespace OutputLight {
enum class Mode { Usb, Pairing, Reconnecting, Ready, Typing, Offline };

inline constexpr char key[] = "ledPercent";
inline constexpr const char* labels[] = {"Off", "25%", "50%", "75%", "100%"};
inline constexpr uint8_t defaultLevel = 1;
inline uint8_t level = defaultLevel;

inline uint8_t decode(const std::string& value) {
    for (uint8_t i=0; i<sizeof(labels)/sizeof(labels[0]); ++i)
        if (value==labels[i]) return i;
    return defaultLevel;
}

// Preview 03's tested intensities at 25%. Each channel is <=50, so
// multiplying by up to four preserves hue without channel overflow.
constexpr uint32_t scale(uint32_t base, uint8_t steps) {
    return base * (steps<=4 ? steps : defaultLevel);
}

// Blink on a timer independent of individual keys.
constexpr uint32_t color(Mode mode, uint32_t elapsed) {
    switch (mode) {
        case Mode::Usb:          return 0x000c00;
        case Mode::Pairing:      return elapsed % 1000 < 500 ? 0x001414 : 0;
        case Mode::Reconnecting: return elapsed % 1000 < 500 ? 0x1c0800 : 0;
        case Mode::Ready:        return 0x00001c;
        case Mode::Typing:       return elapsed % 240 < 120 ? 0 : 0x000032;
        case Mode::Offline:      return 0x180000;
    }
    return 0;
}
}
