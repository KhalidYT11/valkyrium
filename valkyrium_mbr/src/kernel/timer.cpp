#include "timer.hpp"
#include "io.hpp"
#include <stdint.h>

constexpr uint32_t TICKS_PER_FRAME = 39772; // 1,193,182 Hz / 30 FPS
static uint16_t frame_start_pit = 0;

static uint16_t read_pit() {
    outb(0x43, 0x00);
    uint8_t lo = inb(0x40);
    uint8_t hi = inb(0x40);
    return (static_cast<uint16_t>(hi) << 8) | lo;
}

void Timer::init() {
    outb(0x43, 0x34);
    outb(0x40, 0xFF);
    outb(0x40, 0xFF);
    frame_start_pit = read_pit();
}

void Timer::wait_frame() {
    while (true) {
        uint16_t curr = read_pit();
        uint16_t elapsed = (frame_start_pit >= curr)
            ? (frame_start_pit - curr)
            : (frame_start_pit + (0x10000 - curr));
        if (elapsed >= TICKS_PER_FRAME) {
            frame_start_pit = curr;
            break;
        }
    }
}
