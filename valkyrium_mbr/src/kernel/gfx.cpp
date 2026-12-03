#include "gfx.hpp"

// 640 * 480 * 4 = 1,228,800 bytes placed safely at 2MB (0x200000)
static uint32_t* const backbuffer = reinterpret_cast<uint32_t*>(0x200000);

void Gfx::put_pixel(int x, int y, uint32_t rgb) {
    if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT) {
        backbuffer[y * WIDTH + x] = rgb;
    }
}

void Gfx::fill_rect(int x0, int y0, int w, int h, uint32_t rgb) {
    int x1 = x0 + w, y1 = y0 + h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > WIDTH) x1 = WIDTH;
    if (y1 > HEIGHT) y1 = HEIGHT;
    for (int y = y0; y < y1; y++) {
        uint32_t* row = &backbuffer[y * WIDTH];
        for (int x = x0; x < x1; x++) row[x] = rgb;
    }
}

void Gfx::clear(uint32_t rgb) {
    int total = WIDTH * HEIGHT;
    for (int i = 0; i < total; i++) backbuffer[i] = rgb;
}

void Gfx::swap_buffers() {
    uint32_t lfbAddr = *reinterpret_cast<volatile uint32_t*>(0x6000);
    uint32_t pitch   = *reinterpret_cast<volatile uint32_t*>(0x6004);
    uint32_t bpp     = *reinterpret_cast<volatile uint32_t*>(0x6008);

    if (lfbAddr == 0) return;

    uint8_t* dst = reinterpret_cast<uint8_t*>(lfbAddr);
    const uint32_t* src = backbuffer;

    if (bpp == 32) {
        for (int y = 0; y < HEIGHT; y++) {
            uint32_t* d32 = reinterpret_cast<uint32_t*>(dst);
            for (int x = 0; x < WIDTH; x++) d32[x] = src[x];
            dst += pitch;
            src += WIDTH;
        }
    } else {
        for (int y = 0; y < HEIGHT; y++) {
            uint8_t* d24 = dst;
            for (int x = 0; x < WIDTH; x++) {
                uint32_t c = src[x];
                *(d24 + 0) = (uint8_t)(c & 0xFF);
                *(d24 + 1) = (uint8_t)((c >> 8) & 0xFF);
                *(d24 + 2) = (uint8_t)((c >> 16) & 0xFF);
                d24 += 3;
            }
            dst += pitch;
            src += WIDTH;
        }
    }
}
