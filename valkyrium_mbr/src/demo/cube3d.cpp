#include "cube3d.hpp"
#include "qr_data.hpp"
#include "font.hpp"
#include "../kernel/gfx.hpp"
#include "../kernel/math.hpp"
#include "../kernel/input.hpp"
#include "../kernel/io.hpp"
#include <stdint.h>

static uint8_t MAP[12][12];
static int32_t posX = (6 << 16) + 32768;
static int32_t posY = (7 << 16) + 32768;
static int yaw = 768;
static int hintFrames = 0;
static int wakeFrames = 0;
static int baseYaw = 768;
static uint32_t rng = 0x5A3D19C7u;

static uint32_t next_rand() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static inline int32_t iabs(int32_t v) { return (v < 0) ? -v : v; }
static inline int imin(int a, int b) { return (a < b) ? a : b; }
static inline int imax(int a, int b) { return (a > b) ? a : b; }

static uint32_t sample_qr_cube(int u, int v, bool shadeSide) {
    if (u < 0) u = 0;
    if (u >= QR_GRID_SIZE) u = QR_GRID_SIZE - 1;
    if (v < 0) v = 0;
    if (v >= QR_GRID_SIZE) v = QR_GRID_SIZE - 1;

    bool black = (QR_MATRIX[v] & (1u << (QR_GRID_SIZE - 1 - u))) != 0;
    if (black) return 0x00040605;
    return shadeSide ? 0x00BCE4C8 : 0x00D8F8E2;
}

static uint32_t sample_plasma_tex(int u, int v, int tick, int phaseOffset, bool shadeSide) {
    u &= 31; v &= 31;
    int t1 = ((tick * 10) + phaseOffset) & 1023;
    int t2 = ((tick * 14) - phaseOffset) & 1023;

    int32_t s1 = Math::sin((u * 32) + t1) + Math::sin((v * 32) - t1);
    int32_t s2 = Math::cos(((u + v) * 24) + t2) + Math::cos(((u - v) * 24) - t2);
    uint8_t hue = (uint8_t)(((s1 + s2) >> 8) + (tick * 3) + (phaseOffset >> 2));
    uint32_t rgb = CustomFont::hue_to_rgb(hue);

    if (!shadeSide) return rgb;
    return ((((rgb >> 16) & 0xFF) * 7) >> 3) << 16 |
           ((((rgb >> 8)  & 0xFF) * 7) >> 3) << 8  |
           (((rgb & 0xFF) * 7) >> 3);
}
// "zmkadom" Channel Logo with plasma-wave liquid melt (original paper & ink colors, NO rainbow RGB!)
static uint32_t sample_logo_cube(int rawU, int rawV, int tick, bool shadeSide) {
    // Plasma-like 2D sine/cosine wave distortion that melts the logo smoothly
    int t1 = (tick * 9) & 1023;
    int t2 = (tick * 13) & 1023;

    int32_t waveU = Math::sin((rawV * 36) + t1) + Math::cos(((rawU + rawV) * 24) - t2);
    int32_t waveV = Math::cos((rawU * 36) + t2) + Math::sin(((rawU - rawV) * 28) + t1);

    // Subtle downward drip + smooth plasma ripple
    int drip = ((Math::sin((rawU * 48) + (t1 >> 1)) + 16384) * 3) >> 15;
    int u = (rawU + (waveU >> 13)) & 31;
    int v = (rawV + (waveV >> 13) - drip) & 31;

    uint32_t bg = ((v % 5) == 4) ? 0x0088B0D4 : 0x00EAF2EC;
    bool ink = false;

    // 'z'
    if ((v == 13 || v == 18) && u >= 2 && u <= 5) ink = true;
    if (v >= 13 && v <= 18 && u == 5 - ((v - 13) * 3) / 5) ink = true;
    // 'm'
    if (v >= 14 && v <= 18 && (u == 7 || u == 9 || u == 11)) ink = true;
    if (v == 13 && (u == 8 || u == 10)) ink = true;
    // 'k'
    if (v >= 11 && v <= 18 && u == 13) ink = true;
    if ((v == 14 && u == 15) || (v == 15 && u == 14) || (v == 16 && u == 14) || (v == 17 && u == 15) || (v == 18 && u == 15)) ink = true;
    // 'a'
    if ((v == 13 || v == 16 || v == 18) && u >= 17 && u <= 19) ink = true;
    if (v >= 14 && v <= 18 && u == 19) ink = true;
    if (v == 17 && u == 17) ink = true;
    // 'd'
    if (v >= 11 && v <= 18 && u == 23) ink = true;
    if ((v == 14 || v == 18) && (u == 21 || u == 22)) ink = true;
    if (v >= 15 && v <= 17 && u == 21) ink = true;
    // 'o'
    if ((v == 13 || v == 18) && u == 26) ink = true;
    if (v >= 14 && v <= 17 && (u == 25 || u == 27)) ink = true;
    // 'm'
    if (v >= 14 && v <= 18 && (u == 29 || u == 30 || u == 31)) ink = true;
    if (v == 13 && (u == 29 || u == 31)) ink = true;

    if (ink) return 0x00101412;
    if (!shadeSide) return bg;
    return ((((bg >> 16) & 0xFF) * 7) >> 3) << 16 |
           ((((bg >> 8)  & 0xFF) * 7) >> 3) << 8  |
           (((bg & 0xFF) * 7) >> 3);
}

void Cube3D::init() {
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 12; x++) MAP[y][x] = 0;
    }

    // Seed PRNG from PIT timer so every boot scatters the 4 cubes in different random directions!
    outb(0x43, 0x00);
    uint8_t lo = inb(0x40);
    uint8_t hi = inb(0x40);
    rng ^= ((uint32_t)hi << 16) ^ ((uint32_t)lo << 8) ^ 0x9E3779B9u;

    // Player spawns at center (6, 6)
    posX = (6 << 16) + 32768;
    posY = (6 << 16) + 32768;
    hintFrames = 0;
    wakeFrames = 0;

    // Scatter all 4 cubes in random directions around (6, 6) at distance 2..4 tiles
    int qrX = 6, qrY = 3;
    for (uint8_t cubeId = 1; cubeId <= 4; cubeId++) {
        for (int attempt = 0; attempt < 64; attempt++) {
            int cx = 2 + (int)(next_rand() % 8);
            int cy = 2 + (int)(next_rand() % 8);
            int dx = cx - 6, dy = cy - 6;
            if ((dx * dx + dy * dy) < 5) continue; // Keep spawn area clear
            if (MAP[cy][cx] == 0) {
                MAP[cy][cx] = cubeId;
                if (cubeId == 1) { qrX = cx; qrY = cy; }
                break;
            }
        }
    }

    // Face player toward the randomly placed QR cube on spawn so it's immediately visible
    int dx = qrX - 6, dy = qrY - 6;
    if (iabs(dx) > iabs(dy)) {
        yaw = (dx > 0) ? 0 : 512;
    } else {
        yaw = (dy > 0) ? 256 : 768;
    }
    baseYaw = yaw;
    if (false) {
    }
}
void Cube3D::render(int tick) {
    bool wakingUp = (wakeFrames < 105);

    if (wakingUp) {
        // Groggy wake-up head look-around after blinking open (frames 45..104)
        if (wakeFrames >= 45 && wakeFrames < 65) {
            int t = wakeFrames - 45; // 0..19: look left
            yaw = (baseYaw - ((t * 150) / 20)) & 1023;
        } else if (wakeFrames >= 65 && wakeFrames < 90) {
            int t = wakeFrames - 65; // 0..24: look right
            yaw = (baseYaw - 150 + ((t * 300) / 25)) & 1023;
        } else if (wakeFrames >= 90) {
            int t = wakeFrames - 90; // 0..14: settle back on QR cube
            yaw = (baseYaw + 150 - ((t * 150) / 15)) & 1023;
        } else {
            yaw = baseYaw;
        }
    } else {
        // Normal player controls unlocked!
        if (Input::is_down(Input::KEY_LEFT))  yaw = (yaw - 10) & 1023;
        if (Input::is_down(Input::KEY_RIGHT)) yaw = (yaw + 10) & 1023;

        int32_t dirX = Math::cos(yaw), dirY = Math::sin(yaw);
        int32_t planeX = -(dirY * 3) / 4, planeY = (dirX * 3) / 4;

        int32_t moveSpeed = 3200;
        int32_t nextX = posX, nextY = posY;
        if (Input::is_down(Input::KEY_W)) { nextX += (dirX * moveSpeed) >> 14; nextY += (dirY * moveSpeed) >> 14; }
        if (Input::is_down(Input::KEY_S)) { nextX -= (dirX * moveSpeed) >> 14; nextY -= (dirY * moveSpeed) >> 14; }
        if (Input::is_down(Input::KEY_D)) { nextX += (planeX * moveSpeed) >> 14; nextY += (planeY * moveSpeed) >> 14; }
        if (Input::is_down(Input::KEY_A)) { nextX -= (planeX * moveSpeed) >> 14; nextY -= (planeY * moveSpeed) >> 14; }

        int gx = nextX >> 16, gy = nextY >> 16;
        bool hitCube = (gx >= 0 && gx < 12 && gy >= 0 && gy < 12 && MAP[gy][gx] > 0);
        if (!hitCube && gx >= -16 && gx < 28 && gy >= -16 && gy < 28) {
            posX = nextX; posY = nextY;
        }
    }

    int32_t dirX = Math::cos(yaw), dirY = Math::sin(yaw);
    int32_t planeX = -(dirY * 3) / 4, planeY = (dirX * 3) / 4;

    // 1. Animated Periwinkle / Navy / White Static Sky
    uint32_t frameSeed = (uint32_t)(tick * 747796405u) ^ 0x28913364u;
    for (int y = 0; y < 240; y++) {
        uint32_t rowSeed = frameSeed ^ (uint32_t)(y * 2654435761u);
        for (int x = 0; x < Gfx::WIDTH; x++) {
            int sx = (x + (yaw << 1)) >> 1, sy = y >> 1;
            uint32_t h = rowSeed ^ (uint32_t)(sx * 374761393u) ^ (uint32_t)(sy * 668265263u);
            h ^= h >> 15; h *= 2246822519u;
            uint32_t v = (h >> 24) & 3;
            uint32_t col = (v == 0) ? 0x00040805 : (v == 1) ? 0x000F2613 :
                           (v == 2) ? 0x001D4423 : 0x0034683C;
            Gfx::put_pixel(x, y, col);
        }
    }

    // 2. Finite Floating Mint-Teal Floor [1.0 .. 11.0] over Open Animated Static Void
    int32_t rayDirX0 = dirX - planeX, rayDirY0 = dirY - planeY;
    int32_t rayDirX1 = dirX + planeX, rayDirY1 = dirY + planeY;
    for (int y = 240; y < Gfx::HEIGHT; y++) {
        int p = (y == 240) ? 1 : (y - 240);
        int32_t rowDist = (240 << 16) / p;
        int32_t stepX = ((rowDist >> 8) * ((rayDirX1 - rayDirX0) >> 6)) / Gfx::WIDTH;
        int32_t stepY = ((rowDist >> 8) * ((rayDirY1 - rayDirY0) >> 6)) / Gfx::WIDTH;
        int32_t fx = posX + (((rowDist >> 8) * (rayDirX0 >> 6)));
        int32_t fy = posY + (((rowDist >> 8) * (rayDirY0 >> 6)));
        uint32_t rowSeed = frameSeed ^ (uint32_t)(y * 2654435761u);

        for (int x = 0; x < Gfx::WIDTH; x++) {
            bool onPlatform = (fx >= (1 << 16) && fx < (11 << 16) &&
                               fy >= (1 << 16) && fy < (11 << 16));
            uint32_t col;
            if (onPlatform) {
                int tx = fx >> 11, ty = fy >> 11;
                uint32_t h = (uint32_t)(tx * 374761393u) ^ (uint32_t)(ty * 668265263u);
                uint32_t m = (h >> 24) & 3;
                col = (m == 0) ? 0x0024A882 : (m == 1) ? 0x0048E0B4 :
                      (m == 2) ? 0x0074F8D0 : 0x0034C89E;
            } else {
                int sx = (x + (yaw << 1)) >> 1, sy = y >> 1;
                uint32_t h = rowSeed ^ (uint32_t)(sx * 374761393u) ^ (uint32_t)(sy * 668265263u);
                h ^= h >> 15; h *= 2246822519u;
                uint32_t v = (h >> 24) & 3;
                col = (v == 0) ? 0x00040805 : (v == 1) ? 0x000F2613 :
                      (v == 2) ? 0x001D4423 : 0x0034683C;
            }
            Gfx::put_pixel(x, y, col);
            fx += stepX; fy += stepY;
        }
    }

    // 3. 3D Raycast All 4 Cubes (Hidden during initial "NO SIGNAL" static phase frames 0..32)
    if (wakeFrames >= 32) {
        for (int x = 0; x < Gfx::WIDTH; x++) {
            int32_t camX = ((2 * x) << 14) / Gfx::WIDTH - 16384;
            int32_t rayDirX = dirX + ((planeX * camX) >> 14);
            int32_t rayDirY = dirY + ((planeY * camX) >> 14);

            int mapX = posX >> 16, mapY = posY >> 16;
            int32_t deltaDistX = (rayDirX == 0) ? 0x3FFFFFFF : iabs((16384 << 16) / rayDirX);
            int32_t deltaDistY = (rayDirY == 0) ? 0x3FFFFFFF : iabs((16384 << 16) / rayDirY);

            int stepX, stepY;
            int32_t sideDistX, sideDistY;
            if (rayDirX < 0) { stepX = -1; sideDistX = (int32_t)(((int64_t)(posX - (mapX << 16)) * deltaDistX) >> 16); }
            else             { stepX = 1;  sideDistX = (int32_t)(((int64_t)(((mapX + 1) << 16) - posX) * deltaDistX) >> 16); }
            if (rayDirY < 0) { stepY = -1; sideDistY = (int32_t)(((int64_t)(posY - (mapY << 16)) * deltaDistY) >> 16); }
            else             { stepY = 1;  sideDistY = (int32_t)(((int64_t)(((mapY + 1) << 16) - posY) * deltaDistY) >> 16); }

            int hit = 0, side = 0;
            for (int steps = 0; steps < 48; steps++) {
                if (sideDistX < sideDistY) { sideDistX += deltaDistX; mapX += stepX; side = 0; }
                else                       { sideDistY += deltaDistY; mapY += stepY; side = 1; }
                if (mapX < -20 || mapX >= 32 || mapY < -20 || mapY >= 32) break;
                if (mapX >= 0 && mapX < 12 && mapY >= 0 && mapY < 12 && MAP[mapY][mapX] > 0) {
                    hit = MAP[mapY][mapX];
                    break;
                }
            }

            if (hit > 0) {
                int32_t perpWallDist = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
                if (perpWallDist < 4096) perpWallDist = 4096;

                int lineHeight = (480 << 16) / perpWallDist;
                int drawStart = 240 - (lineHeight >> 1);
                int drawEnd   = 240 + (lineHeight >> 1);

                int32_t wallX = (side == 0)
                    ? (posY + (int32_t)(((int64_t)perpWallDist * rayDirY) >> 14))
                    : (posX + (int32_t)(((int64_t)perpWallDist * rayDirX) >> 14));
                int32_t fracX = wallX & 0xFFFF;
                if ((side == 0 && rayDirX < 0) || (side == 1 && rayDirY > 0)) fracX = 0xFFFF - fracX;

                int uQr = (fracX * QR_GRID_SIZE) >> 16;
                int u32 = (fracX >> 11) & 31;

                int y0 = imax(0, drawStart), y1 = imin(Gfx::HEIGHT - 1, drawEnd);
                for (int y = y0; y <= y1; y++) {
                    uint32_t col;
                    int v32 = (((y - drawStart) * 32) / lineHeight) & 31;
                    if (hit == 1)      col = sample_qr_cube(uQr, ((y - drawStart) * QR_GRID_SIZE) / lineHeight, side == 1);
                    else if (hit == 2) col = sample_logo_cube(u32, v32, tick, side == 1);
                    else if (hit == 3) col = sample_plasma_tex(u32, v32, tick, 0, side == 1);
                    else               col = sample_plasma_tex(u32, v32, tick, 340, side == 1);
                    Gfx::put_pixel(x, y, col);
                }
            }
        }
    }

    // 4. "NO SIGNAL" Banner + Eyelid Blinking Effect (frames 0..44)
    if (wakeFrames < 45) {
        if (wakeFrames < 32) {
            Gfx::fill_rect(195, 214, 250, 52, 0x00080A14);
            Gfx::fill_rect(195, 214, 250, 2, 0x00FFFFFF);
            Gfx::fill_rect(195, 264, 250, 2, 0x00FFFFFF);
            CustomFont::draw_text(218, 228, "NO SIGNAL", 4, 0x00FFFFFF, false, 0, true);
        }

        // Compute eyelid opening height (0 = eyes shut, 240 = wide open)
        int openHalf = 240;
        if (wakeFrames < 8)       openHalf = 0;                          // Eyes closed
        else if (wakeFrames < 18) openHalf = ((wakeFrames - 8) * 90) / 10; // Squint open
        else if (wakeFrames < 24) openHalf = 90 - (((wakeFrames - 18) * 90) / 6); // Blink shut
        else if (wakeFrames < 30) openHalf = 0;                          // Brief pause shut
        else                      openHalf = ((wakeFrames - 30) * 240) / 15; // Open wide!

        if (openHalf < 240) {
            int lidH = 240 - openHalf;
            Gfx::fill_rect(0, 0, Gfx::WIDTH, lidH, 0x00020204);
            Gfx::fill_rect(0, Gfx::HEIGHT - lidH, Gfx::WIDTH, lidH, 0x00020204);
        }
    }

    if (wakingUp) {
        wakeFrames++;
    } else if (hintFrames < 90) {
        uint8_t fade = (hintFrames < 60) ? 255 : (uint8_t)(((90 - hintFrames) * 255) / 30);
        uint32_t txtCol = ((uint32_t)fade << 16) | ((uint32_t)fade << 8) | fade;
        CustomFont::draw_text(8, 8, "WASD to move, arrow to rotate", 2, txtCol, false, 0, true);
        hintFrames++;
    }
}
