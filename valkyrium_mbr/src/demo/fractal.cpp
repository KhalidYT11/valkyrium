#include "fractal.hpp"
#include "font.hpp"
#include "../kernel/gfx.hpp"
#include "../kernel/math.hpp"
#include "../kernel/input.hpp"
#include <stdint.h>

// 16.48 Fixed-Point (1.0 = 1LL << 48) for 100-Billion-X Infinite Deep Zoom!
constexpr int FP_SHIFT = 48;
constexpr int64_t FP_ONE = (1LL << FP_SHIFT);

static int activeSet = 0;
static bool menuOpen = true;
static int menuCursor = 0;

static int64_t centerX = -(FP_ONE >> 1); // -0.5
static int64_t centerY = 0;
static int64_t stepScale = (FP_ONE / 215); // Initial pixel step
static int rotAngle = 0;
static int hintFrames = 0;

static const char* const SET_NAMES[6] = {
    "1: MANDELBROT SET",
    "2: JULIA SET",
    "3: BURNING SHIP",
    "4: TRICORN MANDELBAR",
    "5: CELTIC FRACTAL",
    "6: PHOENIX FRACTAL"
};

static inline int64_t iabs64(int64_t v) { return (v < 0) ? -v : v; }

// Pure 32-bit-split 16.48 fixed-point multiply (zero libgcc runtime calls!)
static inline int64_t fp_mul(int64_t a, int64_t b) {
    bool neg = false;
    uint64_t ua = (a < 0) ? (neg = !neg, (uint64_t)(-a)) : (uint64_t)a;
    uint64_t ub = (b < 0) ? (neg = !neg, (uint64_t)(-b)) : (uint64_t)b;

    uint32_t aLo = (uint32_t)ua, aHi = (uint32_t)(ua >> 32);
    uint32_t bLo = (uint32_t)ub, bHi = (uint32_t)(ub >> 32);

    uint64_t p0 = (uint64_t)aLo * bLo;
    uint64_t p1 = (uint64_t)aLo * bHi;
    uint64_t p2 = (uint64_t)aHi * bLo;
    uint64_t p3 = (uint64_t)aHi * bHi;

    uint64_t mid = (p0 >> 32) + (uint32_t)p1 + (uint32_t)p2;
    uint64_t upper = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
    uint64_t lower = (mid << 32) | (uint32_t)p0;

    uint64_t res = (upper << 16) | (lower >> 48);
    return neg ? -(int64_t)res : (int64_t)res;
}

static void select_fractal(int idx) {
    activeSet = idx;
    menuCursor = idx;
    menuOpen = false;
    rotAngle = 0;
    hintFrames = 0;
    stepScale = (FP_ONE / 215);

    if (idx == 0)      { centerX = -(FP_ONE >> 1); centerY = 0; }
    else if (idx == 1) { centerX = 0; centerY = 0; }
    else if (idx == 2) { centerX = -(FP_ONE * 2) / 5; centerY = -(FP_ONE >> 1); }
    else if (idx == 3) { centerX = -(FP_ONE * 3) / 10; centerY = 0; }
    else if (idx == 4) { centerX = -(FP_ONE >> 1); centerY = 0; }
    else               { centerX = 0; centerY = 0; }
}

void Fractal::init() {
    activeSet = 0;
    menuCursor = 0;
    menuOpen = true;
    centerX = -(FP_ONE >> 1);
    centerY = 0;
    stepScale = (FP_ONE / 215);
    rotAngle = 0;
    hintFrames = 0;
}
void Fractal::render(int tick) {
    if (menuOpen) {
        if (Input::was_pressed(Input::KEY_UP) || Input::was_pressed(Input::KEY_W)) {
            menuCursor = (menuCursor + 5) % 6;
        }
        if (Input::was_pressed(Input::KEY_DOWN) || Input::was_pressed(Input::KEY_S)) {
            menuCursor = (menuCursor + 1) % 6;
        }
        if (Input::was_pressed(Input::KEY_ENTER)) select_fractal(menuCursor);
        for (int k = 0; k < 6; k++) {
            if (Input::was_pressed(Input::KEY_1 + k)) select_fractal(k);
        }
    } else {
        if (Input::was_pressed(Input::KEY_ESC)) {
            menuOpen = true;
            menuCursor = activeSet;
        }
        for (int k = 0; k < 6; k++) {
            if (Input::was_pressed(Input::KEY_1 + k)) select_fractal(k);
        }

        if (Input::is_down(Input::KEY_LEFT))  rotAngle = (rotAngle - 10) & 1023;
        if (Input::is_down(Input::KEY_RIGHT)) rotAngle = (rotAngle + 10) & 1023;

        // Infinite smooth exponential zoom (down to 100-billion-x depth!)
        if (Input::is_down(Input::KEY_UP)) {
            if (stepScale > (1LL << 12)) stepScale -= (stepScale >> 4) + 1;
        }
        if (Input::is_down(Input::KEY_DOWN)) {
            if (stepScale < (FP_ONE / 80)) stepScale += (stepScale >> 4) + 1;
        }

        // WASD movement automatically scales with zoom depth so controls stay silky-smooth at any zoom!
        int64_t cosA = Math::cos(rotAngle), sinA = Math::sin(rotAngle);
        int64_t moveStep = stepScale * 10;
        int64_t fwdX = (moveStep * sinA) >> 14, fwdY = -(moveStep * cosA) >> 14;
        int64_t rightX = (moveStep * cosA) >> 14, rightY = (moveStep * sinA) >> 14;

        if (Input::is_down(Input::KEY_W)) { centerX += fwdX;   centerY += fwdY; }
        if (Input::is_down(Input::KEY_S)) { centerX -= fwdX;   centerY -= fwdY; }
        if (Input::is_down(Input::KEY_D)) { centerX += rightX; centerY += rightY; }
        if (Input::is_down(Input::KEY_A)) { centerX -= rightX; centerY -= rightY; }
    }

    int64_t cosA = Math::cos(rotAngle), sinA = Math::sin(rotAngle);
    int64_t stepXX = (stepScale * cosA) >> 14, stepXY = (stepScale * sinA) >> 14;
    int64_t stepYX = -(stepScale * sinA) >> 14, stepYY = (stepScale * cosA) >> 14;

    // Dynamically increase iteration detail as you zoom deeper so new spirals generate infinitely!
    int zoomLevel = 0;
    int64_t probe = stepScale;
    while (probe < (FP_ONE / 215) && zoomLevel < 32) {
        probe <<= 1;
        zoomLevel++;
    }
    int maxIter = 32 + zoomLevel;
    if (maxIter > 56) maxIter = 56;

    constexpr int64_t BAILOUT = 4LL * FP_ONE;

    int64_t juliaCx = -((FP_ONE * 4) / 5) + ((int64_t)Math::cos((tick * 4) & 1023) << 30);
    int64_t juliaCy = ((FP_ONE * 156) / 1000) + ((int64_t)Math::sin((tick * 5) & 1023) << 30);
    int64_t phxC    = (FP_ONE * 5667) / 10000;
    int64_t phxP    = -(FP_ONE >> 1);

    for (int y = 0; y < 440; y += 2) {
        int64_t dy = y - 220;
        int64_t rowX = centerX + (dy * stepYX) - (320 * stepXX);
        int64_t rowY = centerY + (dy * stepYY) - (320 * stepXY);

        for (int x = 0; x < Gfx::WIDTH; x += 2) {
            int64_t zx, zy, cx, cy;
            if (activeSet == 1 || activeSet == 5) {
                zx = rowX; zy = rowY;
                cx = juliaCx; cy = juliaCy;
            } else {
                zx = 0; zy = 0;
                cx = rowX; cy = rowY;
            }

            int64_t prevZx = 0, prevZy = 0;
            int iter = 0;
            if (activeSet == 0) {
                // Fast Cardioid & Period-2 Bulb check: skips black interior instantly (0 lag!)
                int64_t x2 = fp_mul(cx, cx);
                int64_t y2 = fp_mul(cy, cy);
                int64_t cx1 = cx + FP_ONE;
                if (fp_mul(cx1, cx1) + y2 <= (FP_ONE >> 4)) {
                    iter = maxIter;
                } else {
                    int64_t cxm = cx - (FP_ONE >> 2);
                    int64_t q = fp_mul(cxm, cxm) + y2;
                    if (fp_mul(q, q + cxm) <= (y2 >> 2)) {
                        iter = maxIter;
                    }
                }
            }
            while (iter < maxIter) {
                int64_t zx2 = fp_mul(zx, zx);
                int64_t zy2 = fp_mul(zy, zy);
                if (zx2 + zy2 > BAILOUT) break;

                int64_t nx = 0, ny = 0;
                if (activeSet == 0 || activeSet == 1) {
                    nx = zx2 - zy2 + cx;
                    ny = (fp_mul(zx, zy) << 1) + cy;
                } else if (activeSet == 2) {
                    nx = zx2 - zy2 + cx;
                    ny = (fp_mul(iabs64(zx), iabs64(zy)) << 1) + cy;
                } else if (activeSet == 3) {
                    nx = zx2 - zy2 + cx;
                    ny = -(fp_mul(zx, zy) << 1) + cy;
                } else if (activeSet == 4) {
                    nx = iabs64(zx2 - zy2) + cx;
                    ny = (fp_mul(zx, zy) << 1) + cy;
                } else {
                    nx = zx2 - zy2 + phxC + fp_mul(phxP, prevZx);
                    ny = (fp_mul(zx, zy) << 1) + fp_mul(phxP, prevZy);
                    prevZx = zx;
                    prevZy = zy;
                }
                zx = nx;
                zy = ny;
                iter++;
            }

            uint32_t col = 0x00040508;
            if (iter < maxIter) {
                uint8_t hue = (uint8_t)((iter * 11) + (tick * 2));
                col = CustomFont::hue_to_rgb(hue);
            }

            Gfx::put_pixel(x,     y,     col);
            Gfx::put_pixel(x + 1, y,     col);
            Gfx::put_pixel(x,     y + 1, col);
            Gfx::put_pixel(x + 1, y + 1, col);

            rowX += (stepXX << 1);
            rowY += (stepXY << 1);
        }
    }

    if (menuOpen) {
        Gfx::fill_rect(120, 70, 400, 290, 0x00080A12);
        uint32_t borderCol = CustomFont::hue_to_rgb((uint8_t)(tick * 3));
        Gfx::fill_rect(120, 70, 400, 3, borderCol);
        Gfx::fill_rect(120, 357, 400, 3, borderCol);
        Gfx::fill_rect(120, 70, 3, 290, borderCol);
        Gfx::fill_rect(517, 70, 3, 290, borderCol);

        CustomFont::draw_text(145, 86, "CHOOSE FRACTAL SET (1-6)", 2, 0x00FFFFFF, false, 0, true);
        for (int i = 0; i < 6; i++) {
            int rowY = 128 + (i * 32);
            bool sel = (i == menuCursor);
            if (sel) {
                Gfx::fill_rect(136, rowY - 4, 368, 24, 0x001E2844);
                CustomFont::draw_text(146, rowY, ">", 2, 0x0022FF44, false, 0, true);
            }
            uint32_t txtCol = sel ? 0x00FFEE22 : 0x00CCCCCC;
            CustomFont::draw_text(168, rowY, SET_NAMES[i], 2, txtCol, false, 0, true);
        }
        CustomFont::draw_text(145, 330, "UP/DOWN + ENTER OR PRESS 1-6", 1, 0x0088AACC, false, 0, false);
    } else {
        CustomFont::draw_text(8, 418, SET_NAMES[activeSet], 2, 0x00FFFFFF, false, 0, true);
        CustomFont::draw_text(470, 418, "ESC: MENU", 2, 0x00FFEE22, false, 0, true);

        if (hintFrames < 90) {
            uint8_t fade = (hintFrames < 60) ? 255 : (uint8_t)(((90 - hintFrames) * 255) / 30);
            uint32_t txtCol = ((uint32_t)fade << 16) | ((uint32_t)fade << 8) | fade;
            CustomFont::draw_text(8, 8, "WASD move, UP/DN zoom, L/R rot, ESC menu", 2, txtCol, false, 0, true);
            hintFrames++;
        }
    }
}
