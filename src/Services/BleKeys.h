#pragma once
#include <string>
#include <stdint.h>

namespace BleKeys {
// Preflight the whole field. Never type a prefix of unsupported text.
template<class Emit>
bool type(const std::string& text, const uint8_t* us, Emit emit, bool appendEnter = false) {
    if (!us || text.empty() || text.size() > 128) return false;
    for (unsigned char c : text) {
        if (c < 32 || c > 126) return false;
        const auto key = us[c] & 127;
        if (!(key >= 4 && key <= 39) && !(key >= 44 && key <= 56)) return false;
    }
    for (unsigned char c : text) {
        const auto key = us[c];
        if (!emit(key & 128 ? 2 : 0, key & 127)) {
            emit(0, 0);
            return false;
        }
        if (!emit(0, 0)) return false;
    }
    // HID usage 0x28 is Return. Always attempt a neutral release.
    if (appendEnter) {
        const bool pressed = emit(0, 0x28);
        return emit(0, 0) && pressed;
    }
    return true;
}
}
