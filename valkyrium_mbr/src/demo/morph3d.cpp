#include "morph3d.hpp"
#include "font.hpp"
#include "../kernel/gfx.hpp"
#include "../kernel/math.hpp"
#include <stdint.h>

constexpr int U_STEPS   = 24;
constexpr int V_STEPS   = 25;
constexpr int NUM_VERTS = U_STEPS * V_STEPS;
constexpr int MAX_QUADS = U_STEPS * (V_STEPS - 1);

struct Vec3 { int32_t x, y, z; };
struct ScreenPt { int x, y; int32_t z; };
struct QuadFace {
    int x0, y0, x1, y1, x2, y2, x3, y3;
    int32_t avgZ;
    uint32_t rgb;
};

static Vec3 worldVerts[NUM_VERTS];
static ScreenPt projected[NUM_VERTS];
static QuadFace quads[MAX_QUADS];

static inline int32_t iabs(int32_t v) { return (v < 0) ? -v : v; }
static inline int imin(int a, int b) { return (a < b) ? a : b; }
static inline int imax(int a, int b) { return (a > b) ? a : b; }

static uint32_t shade_rgb(uint32_t rgb, int brightness) {
    if (brightness < 45) brightness = 45;
    if (brightness > 255) brightness = 255;
    uint32_t r = (((rgb >> 16) & 0xFF) * (uint32_t)brightness) >> 8;
    uint32_t g = (((rgb >> 8)  & 0xFF) * (uint32_t)brightness) >> 8;
    uint32_t b = ((rgb & 0xFF)         * (uint32_t)brightness) >> 8;
    return (r << 16) | (g << 8) | b;
}

static void fill_triangle_3d(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t col) {
    if (y0 > y1) { int tx = x0, ty = y0; x0 = x1; y0 = y1; x1 = tx; y1 = ty; }
    if (y0 > y2) { int tx = x0, ty = y0; x0 = x2; y0 = y2; x2 = tx; y2 = ty; }
    if (y1 > y2) { int tx = x1, ty = y1; x1 = x2; y1 = y2; x2 = tx; y2 = ty; }

    int totalH = y2 - y0;
    if (totalH < 2) return;

    int32_t area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (iabs(area) < 8) return;

    for (int y = y0; y <= y2; y++) {
        if (y < 0 || y >= 440) continue;
        bool bot = (y > y1) || (y1 == y0);
        int segH = bot ? (y2 - y1) : (y1 - y0);
        if (segH <= 0) continue;

        int32_t a = ((y - y0) << 11) / totalH;
        int32_t b = ((y - (bot ? y1 : y0)) << 11) / segH;

        int ax = x0 + (((x2 - x0) * a) >> 11);
        int bx = bot ? (x1 + (((x2 - x1) * b) >> 11)) : (x0 + (((x1 - x0) * b) >> 11));

        if (ax > bx) { int t = ax; ax = bx; bx = t; }
        ax = imax(0, ax);
        bx = imin(Gfx::WIDTH - 1, bx);
        for (int x = ax; x <= bx; x++) {
            Gfx::put_pixel(x, y, col);
        }
    }
}

void Morph3D::init() {}

static inline int ease_smooth(int t) {
    return (t * t * (768 - 2 * t)) >> 16;
}

static Vec3 eval_morph_vertex(int iv, int iu, int stage, int rawT) {
    int t = ease_smooth(rawT);
    int uAngle = (iu * 1024) / U_STEPS;
    int32_t cosU = Math::cos(uAngle), sinU = Math::sin(uAngle);
    int32_t s = -256 + (iv * 512) / (V_STEPS - 1);

    int32_t sqMax = iabs(cosU);
    if (iabs(sinU) > sqMax) sqMax = iabs(sinU);
    if (sqMax < 1024) sqMax = 1024;

    int32_t cubeHalf = 11000;
    int32_t capRadial = (iv == 0 || iv == V_STEPS - 1) ? 0 : 16384;
    int bodyIdx = (iv <= 1) ? 0 : (iv >= V_STEPS - 2) ? (V_STEPS - 3) : (iv - 1);
    int bodyMax = V_STEPS - 3;

    int32_t cubeZ = -cubeHalf + (bodyIdx * (cubeHalf * 2)) / bodyMax;
    int32_t cubeX = (((cosU * cubeHalf) / sqMax) * capRadial) >> 14;
    int32_t cubeY = (((sinU * cubeHalf) / sqMax) * capRadial) >> 14;

    int32_t cosV = Math::cos(s), sinV = Math::sin(s);
    int32_t ballR = 13200;
    int32_t ballX = (((cosV * cosU) >> 14) * ballR) >> 14;
    int32_t ballY = (((cosV * sinU) >> 14) * ballR) >> 14;
    int32_t ballZ = (sinV * ballR) >> 14;

    if (stage == 0) {
        return {
            cubeX + (((ballX - cubeX) * t) >> 8),
            cubeY + (((ballY - cubeY) * t) >> 8),
            cubeZ + (((ballZ - cubeZ) * t) >> 8)
        };
    }

    int32_t cylR = 6200, cylHalfLen = 16800;
    int32_t cylZ = -cylHalfLen + (bodyIdx * (cylHalfLen * 2)) / bodyMax;
    int32_t cylX = (((cosU * cylR) >> 14) * capRadial) >> 14;
    int32_t cylY = (((sinU * cylR) >> 14) * capRadial) >> 14;

    if (stage == 1) {
        return {
            ballX + (((cylX - ballX) * t) >> 8),
            ballY + (((cylY - ballY) * t) >> 8),
            ballZ + (((cylZ - ballZ) * t) >> 8)
        };
    }

    int32_t bendAngle = (t * 1024) >> 8;
    int32_t tubeR = cylR + (((5600 - cylR) * t) >> 8);
    int32_t openT = (t > 216) ? (((t - 216) * 256) / 40) : 0;
    if (openT > 256) openT = 256;
    int32_t ringCap = capRadial + (((16384 - capRadial) * openT) >> 8);

    int32_t localX = (((cosU * tubeR) >> 14) * ringCap) >> 14;
    int32_t localY = (((sinU * tubeR) >> 14) * ringCap) >> 14;

    if (bendAngle < 32) {
        int32_t curve = ((s * s) >> 8) * bendAngle;
        int32_t approxX = localX - ((cylHalfLen * curve) >> 17);
        int32_t shiftX = (11200 * t) >> 8;
        return { approxX + shiftX, localY, cylZ };
    }

    int32_t halfBend = bendAngle >> 1;
    int32_t majorR = (cylHalfLen * 163) / halfBend;
    int theta = (s * halfBend) >> 8;

    int32_t rDist = majorR + localX;
    int32_t bentX = (((rDist >> 4) * Math::cos(theta)) >> 10) - majorR;
    int32_t bentZ = (((rDist >> 4) * Math::sin(theta)) >> 10);

    int32_t centerOffsetX = (11200 * t) >> 8;
    return { bentX + centerOffsetX, localY, bentZ };
}
void Morph3D::render(int tick) {
    for (int y = 0; y < 440; y++) {
        uint8_t bgHue = (uint8_t)((y >> 2) + (tick >> 1));
        uint32_t darkBg = shade_rgb(CustomFont::hue_to_rgb(bgHue), 36);
        Gfx::fill_rect(0, y, Gfx::WIDTH, 1, darkBg);
    }

    int rotX = (tick * 5) & 1023;
    int rotY = (tick * 8) & 1023;
    int rotZ = (tick * 4) & 1023;

    int cycle = tick % 720;
    int pingPong = (cycle < 360) ? cycle : (719 - cycle);
    int stage = pingPong / 120;
    int rawT = ((pingPong % 120) * 256) / 120;

    int32_t sx = Math::sin(rotX), cx = Math::cos(rotX);
    int32_t sy = Math::sin(rotY), cy = Math::cos(rotY);
    int32_t sz = Math::sin(rotZ), cz = Math::cos(rotZ);

    int idx = 0;
    for (int iv = 0; iv < V_STEPS; iv++) {
        for (int iu = 0; iu < U_STEPS; iu++) {
            Vec3 p = eval_morph_vertex(iv, iu, stage, rawT);

            int32_t y1 = (p.y * cx - p.z * sx) >> 14;
            int32_t z1 = (p.y * sx + p.z * cx) >> 14;
            int32_t x2 = (p.x * cy + z1 * sy) >> 14;
            int32_t z2 = (-p.x * sy + z1 * cy) >> 14;
            int32_t x3 = (x2 * cz - y1 * sz) >> 14;
            int32_t y3 = (x2 * sz + y1 * cz) >> 14;

            worldVerts[idx] = { x3, y3, z2 };
            int32_t depth = z2 + 54000;
            if (depth < 16000) depth = 16000;

            projected[idx] = {
                320 + (int)((x3 * 380) / depth),
                216 + (int)((y3 * 380) / depth),
                z2
            };
            idx++;
        }
    }

    int qCount = 0;
    for (int iv = 0; iv < V_STEPS - 1; iv++) {
        for (int iu = 0; iu < U_STEPS; iu++) {
            int nextU = (iu + 1) % U_STEPS;
            int i0 = iv * U_STEPS + iu;
            int i1 = iv * U_STEPS + nextU;
            int i2 = (iv + 1) * U_STEPS + nextU;
            int i3 = (iv + 1) * U_STEPS + iu;

            int32_t avgZ = (projected[i0].z + projected[i1].z + projected[i2].z + projected[i3].z) >> 2;
            int32_t ax = (worldVerts[i2].x - worldVerts[i0].x) >> 6;
            int32_t ay = (worldVerts[i2].y - worldVerts[i0].y) >> 6;
            int32_t bx = (worldVerts[i3].x - worldVerts[i1].x) >> 6;
            int32_t by = (worldVerts[i3].y - worldVerts[i1].y) >> 6;
            int32_t nz = (ax * by - ay * bx) >> 7;
            if (nz < 0) nz = -nz;

            int light = 110 + (nz > 145 ? 145 : nz) - ((avgZ + 14000) >> 8);
            uint8_t hue = (uint8_t)((tick * 2) + (iu * 10) + (iv * 10));
            uint32_t shaded = shade_rgb(CustomFont::hue_to_rgb(hue), light);

            quads[qCount++] = {
                projected[i0].x, projected[i0].y,
                projected[i1].x, projected[i1].y,
                projected[i2].x, projected[i2].y,
                projected[i3].x, projected[i3].y,
                avgZ, shaded
            };
        }
    }

    for (int i = 1; i < qCount; i++) {
        QuadFace key = quads[i];
        int j = i - 1;
        while (j >= 0 && quads[j].avgZ < key.avgZ) {
            quads[j + 1] = quads[j];
            j--;
        }
        quads[j + 1] = key;
    }

    for (int i = 0; i < qCount; i++) {
        const QuadFace& q = quads[i];
        if (q.y0 != q.y1 || q.x0 != q.x1) {
            fill_triangle_3d(q.x0, q.y0, q.x1, q.y1, q.x2, q.y2, q.rgb);
        }
        if (q.y2 != q.y3 || q.x2 != q.x3) {
            fill_triangle_3d(q.x0, q.y0, q.x2, q.y2, q.x3, q.y3, q.rgb);
        }
    }
}
