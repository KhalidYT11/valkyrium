#pragma once
#include <stdint.h>

namespace CustomFont {
    // HSV-to-RGB helper (hue: 0..255 -> 0x00RRGGBB)
    uint32_t hue_to_rgb(uint8_t hue);

    // Draw a single vector-stroke glyph at (x, y)
    void draw_char(int x, int y, char ch, int scale, uint32_t color, bool oppositeRgb, int tick, bool bold = true);

    // Draw a string and return its total pixel width
    int draw_text(int x, int y, const char* str, int scale, uint32_t color, bool oppositeRgb, int tick, bool bold = true);

    // Draw a centered integer (for the 120 -> 0 countdown)
    void draw_number_centered(int centerX, int y, int num, int scale, uint32_t color, bool bold = false);
}
