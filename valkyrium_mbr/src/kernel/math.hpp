#pragma once
#include <stdint.h>

namespace Math {
    void init();
    // Angle: 0..1023 (full circle = 1024). Returns fixed-point [-16384 .. +16384]
    int32_t sin(int angle);
    int32_t cos(int angle);
}
