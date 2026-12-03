#pragma once
#include <stdint.h>

namespace Gfx {
    constexpr int WIDTH = 640;
    constexpr int HEIGHT = 480;

    void put_pixel(int x, int y, uint32_t rgb);
    void fill_rect(int x0, int y0, int w, int h, uint32_t rgb);
    void clear(uint32_t rgb);
    void swap_buffers();
}
