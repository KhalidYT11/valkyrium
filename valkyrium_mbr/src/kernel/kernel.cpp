#include "gfx.hpp"
#include "math.hpp"
#include "timer.hpp"
#include "input.hpp"
#include "../demo/font.hpp"
#include "../demo/morph3d.hpp"
#include "../demo/plasma.hpp"
#include "../demo/fractal.hpp"
#include "../demo/cube3d.hpp"
#include <stdint.h>

static const char BANNER_MSG[] =
    "if you see this screen, you pc have been destoryed by valkyrium, "
    "made by zmkadom , soo after 120 seconds , an 3d cube thing would appear, "
    "soo i hope you enjoy this + there is qr code in this experinece , and bye!";

extern "C" void kmain() {
    Math::init();
    Timer::init();
    Input::init();
    Morph3D::init();
    Plasma::init();
    Fractal::init();
    Cube3D::init();

    int tick = 0;
    int scrollX = Gfx::WIDTH;
    bool bannerDone = false;
    int countdown = 120;
    int secFrames = 0;
    bool prevX = false;

    while (true) {
        Input::poll();

        bool curX = Input::is_down(Input::KEY_X);
        if (curX && !prevX) {
            if (!bannerDone) { bannerDone = true; countdown = 120; secFrames = 0; }
            else if (countdown > 90) { countdown = 90; secFrames = 0; Plasma::init(); }
            else if (countdown > 60) { countdown = 60; secFrames = 0; Fractal::init(); }
            else if (countdown > 0)  { countdown = 0;  secFrames = 0; Cube3D::init(); }
            else { countdown = 120; bannerDone = false; scrollX = Gfx::WIDTH; }
        }
        prevX = curX;

        if (bannerDone && countdown > 0) {
            if (++secFrames >= 30) {
                secFrames = 0;
                countdown--;
                if (countdown == 0) Cube3D::init();
            }
        }

        if (countdown == 0 && bannerDone) {
            // Post-60s Finale: Full-Screen 3D QR Cube Explorer (matching screenshot!)
            Cube3D::render(tick);
        } else {
            if (countdown > 90) {
                Morph3D::render(tick);
            } else if (countdown > 60) {
                Plasma::render(tick);
            } else {
                Fractal::render(tick);
            }

            if (!bannerDone) {
                for (int y = 440; y < Gfx::HEIGHT; y++) {
                    for (int x = 0; x < Gfx::WIDTH; x++) {
                        uint8_t bgHue = (uint8_t)((x >> 1) + y + (tick * 4));
                        Gfx::put_pixel(x, y, CustomFont::hue_to_rgb(bgHue));
                    }
                }
                int totalW = CustomFont::draw_text(scrollX, 448, BANNER_MSG, 3, 0x00FFFFFF, true, tick, true);
                scrollX -= 4;
                if (scrollX < -totalW) bannerDone = true;
            } else {
                Gfx::fill_rect(0, 440, Gfx::WIDTH, 40, 0x00050608);
                int elapsed = ((120 - countdown) * 30) + secFrames;
                int fillW = (elapsed * 600) / 3600;
                if (fillW > 600) fillW = 600;
                Gfx::fill_rect(20, 446, fillW, 28, 0x0022E022);
                CustomFont::draw_number_centered(320, 453, countdown, 2, 0x00FFFFFF, false);
            }
        }

        Gfx::swap_buffers();
        Timer::wait_frame();
        tick++;
    }
}
