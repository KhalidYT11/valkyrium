#pragma once
#include <stdint.h>

namespace Input {
    constexpr uint8_t KEY_ESC       = 0x01;
    constexpr uint8_t KEY_1         = 0x02;
    constexpr uint8_t KEY_2         = 0x03;
    constexpr uint8_t KEY_3         = 0x04;
    constexpr uint8_t KEY_4         = 0x05;
    constexpr uint8_t KEY_5         = 0x06;
    constexpr uint8_t KEY_6         = 0x07;
    constexpr uint8_t KEY_BACKSPACE = 0x0E;
    constexpr uint8_t KEY_ENTER     = 0x1C;
    constexpr uint8_t KEY_W         = 0x11;
    constexpr uint8_t KEY_R         = 0x13;
    constexpr uint8_t KEY_A         = 0x1E;
    constexpr uint8_t KEY_S         = 0x1F;
    constexpr uint8_t KEY_D         = 0x20;
    constexpr uint8_t KEY_H         = 0x23;
    constexpr uint8_t KEY_X         = 0x2D;
    constexpr uint8_t KEY_UP        = 0x48;
    constexpr uint8_t KEY_LEFT      = 0x4B;
    constexpr uint8_t KEY_RIGHT     = 0x4D;
    constexpr uint8_t KEY_DOWN      = 0x50;

    void init();
    void poll();
    bool is_down(uint8_t scancode);
    bool was_pressed(uint8_t scancode);
    char poll_hex_char();
}
