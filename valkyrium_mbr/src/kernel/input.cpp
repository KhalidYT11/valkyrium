#include "input.hpp"
#include "io.hpp"

static bool key_down[128];
static bool key_prev[128];
static bool e0_prefix = false;

static void kbd_wait_write() {
    int timeout = 100000;
    while (timeout-- && (inb(0x64) & 2));
}

void Input::init() {
    for (int i = 0; i < 128; i++) {
        key_down[i] = false;
        key_prev[i] = false;
    }
    e0_prefix = false;

    // Drain any stale boot bytes
    int limit = 1024;
    while ((inb(0x64) & 1) && limit--) inb(0x60);

    // Set slowest typematic repeat rate (0x7F) to prevent VMware PS/2 queue flooding
    kbd_wait_write();
    outb(0x60, 0xF3);
    kbd_wait_write();
    outb(0x60, 0x7F);

    limit = 256;
    while ((inb(0x64) & 1) && limit--) inb(0x60);
}

void Input::poll() {
    for (int i = 0; i < 128; i++) key_prev[i] = key_down[i];

    // Drain the ENTIRE PS/2 FIFO buffer every frame (no backlog delay!)
    int safety = 0;
    while ((inb(0x64) & 1) && safety++ < 1024) {
        uint8_t status = inb(0x64);
        uint8_t data = inb(0x60);
        if (status & 0x20) continue;
        if (data == 0xFA || data == 0xFE) continue;
        if (data == 0xE0) { e0_prefix = true; continue; }

        uint8_t code = data & 0x7F;
        bool released = (data & 0x80) != 0;

        if (e0_prefix && (code == 0x2A || code == 0x36)) {
            e0_prefix = false;
            continue;
        }
        e0_prefix = false;
        key_down[code] = !released;
    }
}

bool Input::is_down(uint8_t scancode) { return key_down[scancode & 0x7F]; }
bool Input::was_pressed(uint8_t scancode) {
    uint8_t c = scancode & 0x7F;
    return key_down[c] && !key_prev[c];
}

char Input::poll_hex_char() {
    for (uint8_t sc = 0x02; sc <= 0x0A; sc++) {
        if (was_pressed(sc)) return '1' + (sc - 0x02);
    }
    if (was_pressed(0x0B)) return '0';
    if (was_pressed(0x1E)) return 'A';
    if (was_pressed(0x30)) return 'B';
    if (was_pressed(0x2E)) return 'C';
    if (was_pressed(0x20)) return 'D';
    if (was_pressed(0x12)) return 'E';
    if (was_pressed(0x21)) return 'F';
    if (was_pressed(KEY_BACKSPACE)) return '\b';
    if (was_pressed(KEY_R)) return 'R';
    return 0;
}
