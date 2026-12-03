#include "plasma.hpp"
#include "font.hpp"
#include "../kernel/gfx.hpp"
#include "../kernel/math.hpp"
#include "../kernel/input.hpp"
#include <stdint.h>

static int32_t camX = 0, camY = 0;
static int camAngle = 0;
static int32_t camZoom = 52;
static int hintFrames = 0;
static bool editingHex = false;

static char hexBuf[9] = { '9', 'E', '3', '7', '7', '9', 'B', '9', 0 };
static int hexLen = 8;
static uint32_t seedVal = 0x9E3779B9u;

static inline int32_t iabs(int32_t v) { return (v < 0) ? -v : v; }

static int32_t isqrt(int32_t n) {
    if (n <= 0) return 0;
    int32_t x = n, y = (x + 1) >> 1;
    int iter = 0;
    while (y < x && iter++ < 16) { x = y; y = (x + n / x) >> 1; }
    return x;
}

static void sync_seed_from_hex() {
    uint32_t val = 0;
    for (int i = 0; i < hexLen; i++) {
        char c = hexBuf[i];
        uint32_t nib = (c >= '0' && c <= '9') ? (uint32_t)(c - '0') : (uint32_t)(c - 'A' + 10);
        val = (val << 4) | nib;
    }
    seedVal = val ^ 0xA5A55A5Au;
}

static void randomize_hex(int tick) {
    uint32_t r = seedVal ^ (uint32_t)(tick * 2654435761u) ^ 0x13579BDFu;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    for (int i = 0; i < 8; i++) {
        uint8_t nib = (r >> ((7 - i) * 4)) & 0x0F;
        hexBuf[i] = (nib < 10) ? ('0' + nib) : ('A' + (nib - 10));
    }
    hexBuf[8] = 0;
    hexLen = 8;
    sync_seed_from_hex();
}

void Plasma::init() {
    camX = 0; camY = 0;
    camAngle = 0; camZoom = 52;
    hintFrames = 0;
    editingHex = false;
    sync_seed_from_hex();
}
void Plasma::render(int tick) {
    if (!editingHex) {
        if (Input::was_pressed(Input::KEY_H)) {
            editingHex = true;
        } else {
            if (Input::was_pressed(Input::KEY_R)) randomize_hex(tick);
            if (Input::is_down(Input::KEY_LEFT))  camAngle = (camAngle - 10) & 1023;
            if (Input::is_down(Input::KEY_RIGHT)) camAngle = (camAngle + 10) & 1023;
            if (Input::is_down(Input::KEY_UP))    { if (camZoom > 8)  camZoom -= 2; }
            if (Input::is_down(Input::KEY_DOWN))  { if (camZoom < 120) camZoom += 2; }

            int32_t cosA = Math::cos(camAngle), sinA = Math::sin(camAngle);
            int32_t moveSpeed = camZoom * 14;
            int32_t fwdX = (sinA * moveSpeed) >> 14, fwdY = -(cosA * moveSpeed) >> 14;
            int32_t rightX = (cosA * moveSpeed) >> 14, rightY = (sinA * moveSpeed) >> 14;

            if (Input::is_down(Input::KEY_W)) { camX += fwdX;   camY += fwdY; }
            if (Input::is_down(Input::KEY_S)) { camX -= fwdX;   camY -= fwdY; }
            if (Input::is_down(Input::KEY_D)) { camX += rightX; camY += rightY; }
            if (Input::is_down(Input::KEY_A)) { camX -= rightX; camY -= rightY; }
        }
    } else {
        if (Input::was_pressed(Input::KEY_ESC) || Input::was_pressed(Input::KEY_ENTER)) {
            editingHex = false;
        } else {
            char ch = Input::poll_hex_char();
            if (ch == '\b') {
                if (hexLen > 0) { hexBuf[--hexLen] = 0; sync_seed_from_hex(); }
            } else if (ch == 'R') {
                randomize_hex(tick);
            } else if (ch != 0) {
                if (hexLen >= 8) {
                    for (int i = 0; i < 7; i++) hexBuf[i] = hexBuf[i + 1];
                    hexBuf[7] = ch;
                    hexLen = 8;
                } else {
                    hexBuf[hexLen++] = ch;
                    hexBuf[hexLen] = 0;
                }
                sync_seed_from_hex();
            }
        }
    }

    int32_t cosA = Math::cos(camAngle), sinA = Math::sin(camAngle);
    int mode = (int)(seedVal & 3);
    int freqShift = 5 + (int)((seedVal >> 2) & 1);
    int t1 = ((tick * 7)  + (int)((seedVal >> 4)  & 1023)) & 1023;
    int t2 = ((tick * 11) + (int)((seedVal >> 14) & 1023)) & 1023;
    int t3 = ((tick * 5)  + (int)((seedVal >> 22) & 1023)) & 1023;

    int32_t stepXX = (cosA * camZoom) >> 14, stepXY = (sinA * camZoom) >> 14;
    int32_t stepYX = (-sinA * camZoom) >> 14, stepYY = (cosA * camZoom) >> 14;

    for (int y = 0; y < 440; y++) {
        int py = (mode == 2) ? (220 - iabs(y - 220)) : y;
        int32_t dy = py - 220;
        int32_t wx = camX + (dy * stepYX) - (320 * stepXX);
        int32_t wy = camY + (dy * stepYY) - (320 * stepXY);

        for (int x = 0; x < Gfx::WIDTH; x++) {
            int32_t curX = wx, curY = wy;
            if (mode == 2 && x > 320) {
                int mirrorDx = (x - 320) * 2;
                curX -= mirrorDx * stepXX; curY -= mirrorDx * stepXY;
            }

            int32_t v1 = Math::sin((curX >> freqShift) + t1) + Math::sin((curY >> freqShift) - t1);
            int32_t v2 = Math::cos((curX >> 6) - t2) + Math::cos((curY >> 6) + t2);
            int32_t v3;
            if (mode == 1) {
                int32_t rx = (curX >> 7), ry = (curY >> 7);
                v3 = Math::sin((isqrt(rx * rx + ry * ry) << 3) - t2 * 2) + Math::cos(((curX - curY) >> 6) + t3);
            } else {
                v3 = Math::sin(((curX + curY) >> 6) + t1) + Math::cos(((curX - curY) >> 6) - t3);
            }

            uint8_t r = 0, g = 0, b = 0;
            if (mode == 0 || mode == 2) {
                int32_t cR = Math::sin(((v1 + v3) >> 7) + t1);
                int32_t cG = Math::cos(((v2 + v3) >> 7) - t2);
                int32_t cB = Math::sin(((v1 - v2) >> 7) + t3);
                r = (cR > 0) ? (uint8_t)((cR * 255) >> 14) : 0;
                g = (cG > 0) ? (uint8_t)((cG * 255) >> 14) : 0;
                b = (cB > 11000) ? (uint8_t)(((cB - 11000) * 255) >> 12) : 0;
            } else if (mode == 1) {
                int32_t cR = Math::sin(((v1 + v3) >> 7) + t2);
                int32_t cG = Math::sin(((v2 + v3) >> 7) + t1 + 340);
                int32_t cB = Math::cos(((v1 + v2) >> 7) - t3);
                r = (cR > -2000) ? (uint8_t)(((cR + 2000) * 255) / 18384) : 0;
                g = (cG > 0)     ? (uint8_t)((cG * 255) >> 14) : 0;
                b = (cB > 6000)  ? (uint8_t)(((cB - 6000) * 255) / 10384) : 0;
            } else {
                int32_t sum = (v1 + v2 + v3) >> 7;
                r = (uint8_t)(((Math::sin(sum + t1) + 16384) * 255) >> 15);
                g = (uint8_t)(((Math::sin(sum + t1 + 341) + 16384) * 255) >> 15);
                b = (uint8_t)(((Math::sin(sum + t1 + 682) + 16384) * 255) >> 15);
            }

            Gfx::put_pixel(x, y, ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
            wx += stepXX; wy += stepXY;
        }
    }

    // Top-Right Hex Box (Yellow when editing, White when viewing)
    char label[18] = { 'H', 'E', 'X', ':', ' ', 0 };
    for (int i = 0; i < hexLen; i++) label[5 + i] = hexBuf[i];
    if (editingHex && ((tick >> 3) & 1)) {
        label[5 + hexLen] = '_';
        label[6 + hexLen] = 0;
    } else {
        label[5 + hexLen] = 0;
    }
    uint32_t hexCol = editingHex ? 0x00FFEE22 : 0x00FFFFFF;
    CustomFont::draw_text(410, 416, label, 2, hexCol, false, 0, true);

    if (editingHex) {
        CustomFont::draw_text(330, 396, "TYPE 0-F, BACKSPACE, ESC", 1, 0x00FFEE22, false, 0, true);
    } else if (hintFrames < 90) {
        uint8_t fade = (hintFrames < 60) ? 255 : (uint8_t)(((90 - hintFrames) * 255) / 30);
        uint32_t txtCol = ((uint32_t)fade << 16) | ((uint32_t)fade << 8) | fade;
        CustomFont::draw_text(8, 8, "WASD move, arrows rot zoom, H hex, R rand", 2, txtCol, false, 0, true);
        hintFrames++;
    }
}
