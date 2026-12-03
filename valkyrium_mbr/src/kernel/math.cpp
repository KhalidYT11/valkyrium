#include "math.hpp"

static int32_t sin_table[1024];

void Math::init() {
    // Bhaskara/parabolic quarter-wave approximation scaled to 16384
    for (int i = 0; i < 1024; i++) {
        int q = i & 255;
        if (i & 256) q = 256 - q;
        // sin(x) approx: (4 * x * (256 - x)) / (256 * 256) with peak correction
        int32_t num = 4 * q * (512 - q);
        int32_t val = (num * 16384) / 262144;
        sin_table[i] = (i & 512) ? -val : val;
    }
}

int32_t Math::sin(int angle) {
    return sin_table[angle & 1023];
}

int32_t Math::cos(int angle) {
    return sin_table[(angle + 256) & 1023];
}
