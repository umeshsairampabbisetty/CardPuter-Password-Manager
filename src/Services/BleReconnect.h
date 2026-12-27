#pragma once
#include <cstdint>

// Foreground only. A single window covers advertising and authentication.
class BleReconnect {
    uint32_t since = 0;
    bool waiting = false, advertised = false;
public:
    enum Step { Idle, Advertise, Stop };
    void reset() { waiting = advertised = false; }
    Step tick(uint32_t now, bool lost, bool ready, bool eligible) {
        if (!eligible) { reset(); return Stop; }
        if (ready) { reset(); return Idle; }
        if (lost && !waiting) { waiting=true; since=now; }
        if (!waiting) return Idle;
        const uint32_t age=now-since;
        if (age>=90000) { reset(); return Stop; }
        if (lost && !advertised && age>=650) {
            advertised=true;
            return Advertise;
        }
        return Idle;
    }
};
