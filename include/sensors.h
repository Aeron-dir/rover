#pragma once
#include <stdint.h>

namespace Sensors {
    struct Reading {
        float cm;
        unsigned long measuredAt;
        bool valid;
    };
    struct Distances {
        Reading left;
        Reading right;
        uint32_t pairNumber;
    };
    void begin();
    void update();
    Distances getDistances();
    bool fresh(const Reading& reading);
}
