#include "payload2.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <thread>
#include <cmath>
#include <cstdlib>
#include <ctime>

#pragma comment(lib, "winmm.lib")

namespace {
    struct Vec3 {
        float x;
        float y;
        float z;
    };

    struct BouncingIcon {
        float x;
        float y;
        float vx;
        float vy;
    };

    BYTE EvalBytebeat2(DWORD t) {
        return static_cast<BYTE>((((t * ((t >> 10 | t >> 6) & 31)) ^ (t >> 4)) + ((t >> 2) & 15)) & 0xFF);
    }

    bool ShouldStop(const std::atomic<bool>* stopFlag) {
        if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0) {
            return true;
        }
        return (stopFlag != nullptr && stopFlag->load());
    }

    Vec3 RotateXYZ(Vec3 v, float ax, float ay, float az) {
        // Rotate around X
        float cosX = std::cos(ax), sinX = std::sin(ax);
        float y1 = v.y * cosX - v.z * sinX;
        float z1 = v.y * sinX + v.z * cosX;
        float x1 = v.x;

        // Rotate around Y
        float cosY = std::cos(ay), sinY = std::sin(ay);
        float x2 = x1 * cosY + z1 * sinY;
        float z2 = -x1 * sinY + z1 * cosY;
        float y2 = y1;

        // Rotate around Z
        float cosZ = std::cos(az), sinZ = std::sin(az);
        float x3 = x2 * cosZ - y2 * sinZ;
        float y3 = x2 * sinZ + y2 * cosZ;
        float z3 = z2;

        return { x3, y3, z3 };
    }

    void DrawBouncing3DCube(
        HDC hdc,
        float cx,
        float cy,
        float scale,
        float fov,
        float viewerDist,
        float ax,
        float ay,
        float az,
        COLORREF lineColor
    ) {
        static const Vec3 cubeVerts[8] = {
            { -1.0f, -1.0f, -1.0f },
            {  1.0f, -1.0f, -1.0f },
            {  1.0f,  1.0f, -1.0f },
            { -1.0f,  1.0f, -1.0f },
            { -1.0f, -1.0f,  1.0f },
            {  1.0f, -1.0f,  1.0f },
            {  1.0f,  1.0f,  1.0f },
            { -1.0f,  1.0f,  1.0f }
        };

        static const int edges[12][2] = {
            { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, // back face
            { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 }, // front face
            { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }  // connecting edges
        };

        POINT projected[8] = {};
        for (int i = 0; i < 8; ++i) {
            Vec3 r = RotateXYZ(cubeVerts[i], ax, ay, az);
            float denom = viewerDist + r.z;
            if (denom < 0.5f) {
                denom = 0.5f;
            }
            float factor = (fov / denom) * scale;
            projected[i].x = static_cast<LONG>(cx + r.x * factor);
            projected[i].y = static_cast<LONG>(cy + r.y * factor);
        }

        HPEN hPen = CreatePen(PS_SOLID, 3, lineColor);
        if (!hPen) {
            return;
        }

        HGDIOBJ oldPen = SelectObject(hdc, hPen);
        for (int e = 0; e < 12; ++e) {
            const POINT& p0 = projected[edges[e][0]];
            const POINT& p1 = projected[edges[e][1]];
            MoveToEx(hdc, p0.x, p0.y, nullptr);
            LineTo(hdc, p1.x, p1.y);
        }
        SelectObject(hdc, oldPen);
        DeleteObject(hPen);
    }

    void PlayBytebeat2UntilStopped(const std::atomic<bool>* stopFlag, const std::atomic<bool>& localStop) {
        const DWORD sampleRate = 8000;
        const UINT bufferCount = 4;
        const DWORD chunkSamples = 400;

        WAVEFORMATEX wfx = {};
        wfx.wFormatTag = WAVE_FORMAT_PCM;
        wfx.nChannels = 1;
        wfx.nSamplesPerSec = sampleRate;
        wfx.wBitsPerSample = 8;
        wfx.nBlockAlign = 1;
        wfx.nAvgBytesPerSec = sampleRate;

        HWAVEOUT hWaveOut = nullptr;
        if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR || !hWaveOut) {
            return;
        }

        WAVEHDR headers[bufferCount] = {};
        BYTE buffers[bufferCount][chunkSamples] = {};

        for (UINT i = 0; i < bufferCount; ++i) {
            headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i]);
            headers[i].dwBufferLength = chunkSamples;
            waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        }

        DWORD t = 0;
        UINT nextIdx = 0;

        while (!localStop.load() && !ShouldStop(stopFlag)) {
            WAVEHDR& hdr = headers[nextIdx];
            if (hdr.dwFlags & WHDR_PREPARED) {
                if (hdr.dwFlags & WHDR_INQUEUE) {
                    Sleep(10);
                    continue;
                }
                for (DWORD s = 0; s < chunkSamples; ++s, ++t) {
                    buffers[nextIdx][s] = EvalBytebeat2(t);
                }
                waveOutWrite(hWaveOut, &hdr, sizeof(WAVEHDR));
                nextIdx = (nextIdx + 1) % bufferCount;
            }
        }

        waveOutReset(hWaveOut);
        for (UINT i = 0; i < bufferCount; ++i) {
            waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        }
        waveOutClose(hWaveOut);
    }
} // namespace

void runpayload2(const std::atomic<bool>* stopFlag) {
    srand(static_cast<unsigned int>(time(nullptr)));

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (screenW <= 64 || screenH <= 64) {
        return;
    }

    HICON hErrIcon = LoadIconA(nullptr, MAKEINTRESOURCEA(32513)); // IDI_ERROR
    HCURSOR hArrowCur = LoadCursorA(nullptr, MAKEINTRESOURCEA(32512)); // IDC_ARROW

    const int iconW = GetSystemMetrics(SM_CXICON);
    const int iconH = GetSystemMetrics(SM_CYICON);

    float cubeX = static_cast<float>(screenW) * 0.5f;
    float cubeY = static_cast<float>(screenH) * 0.5f;
    float cubeVx = 9.5f;
    float cubeVy = 7.5f;
    const float cubeRadius = 90.0f;

    float ax = 0.0f;
    float ay = 0.0f;
    float az = 0.0f;

    const int iconCount = 6;
    BouncingIcon icons[6] = {};
    for (int i = 0; i < iconCount; ++i) {
        icons[i].x = static_cast<float>(40 + (rand() % (screenW - iconW - 80)));
        icons[i].y = static_cast<float>(40 + (rand() % (screenH - iconH - 80)));
        icons[i].vx = static_cast<float>((rand() % 2 == 0 ? 1 : -1) * (6 + (rand() % 8)));
        icons[i].vy = static_cast<float>((rand() % 2 == 0 ? 1 : -1) * (6 + (rand() % 8)));
    }

    std::atomic<bool> localStop{ false };
    std::thread audioThread(PlayBytebeat2UntilStopped, stopFlag, std::ref(localStop));

    int frame = 0;
    while (!ShouldStop(stopFlag)) {
        // 1. Random cursor teleportation
        int curX = rand() % screenW;
        int curY = rand() % screenH;
        SetCursorPos(curX, curY);

        // 2. Update bouncing 3D cube
        cubeX += cubeVx;
        cubeY += cubeVy;
        if (cubeX - cubeRadius < 0.0f) {
            cubeX = cubeRadius;
            cubeVx = -cubeVx;
        }
        else if (cubeX + cubeRadius > static_cast<float>(screenW)) {
            cubeX = static_cast<float>(screenW) - cubeRadius;
            cubeVx = -cubeVx;
        }
        if (cubeY - cubeRadius < 0.0f) {
            cubeY = cubeRadius;
            cubeVy = -cubeVy;
        }
        else if (cubeY + cubeRadius > static_cast<float>(screenH)) {
            cubeY = static_cast<float>(screenH) - cubeRadius;
            cubeVy = -cubeVy;
        }

        ax += 0.07f;
        ay += 0.11f;
        az += 0.05f;

        // 3. Update bouncing error icons
        for (int i = 0; i < iconCount; ++i) {
            icons[i].x += icons[i].vx;
            icons[i].y += icons[i].vy;

            if (icons[i].x < 0.0f) {
                icons[i].x = 0.0f;
                icons[i].vx = -icons[i].vx;
            }
            else if (icons[i].x + iconW > static_cast<float>(screenW)) {
                icons[i].x = static_cast<float>(screenW - iconW);
                icons[i].vx = -icons[i].vx;
            }

            if (icons[i].y < 0.0f) {
                icons[i].y = 0.0f;
                icons[i].vy = -icons[i].vy;
            }
            else if (icons[i].y + iconH > static_cast<float>(screenH)) {
                icons[i].y = static_cast<float>(screenH - iconH);
                icons[i].vy = -icons[i].vy;
            }
        }

        HDC hdcScreen = GetDC(nullptr);
        if (hdcScreen) {
            // Draw extra cursor stamps at random locations for visual noise
            if (hArrowCur) {
                for (int c = 0; c < 4; ++c) {
                    int stampX = rand() % screenW;
                    int stampY = rand() % screenH;
                    DrawIcon(hdcScreen, stampX, stampY, reinterpret_cast<HICON>(hArrowCur));
                }
            }

            // Draw bouncing error icons
            if (hErrIcon) {
                for (int i = 0; i < iconCount; ++i) {
                    DrawIconEx(
                        hdcScreen,
                        static_cast<int>(icons[i].x),
                        static_cast<int>(icons[i].y),
                        hErrIcon,
                        iconW,
                        iconH,
                        0,
                        nullptr,
                        DI_NORMAL
                    );
                }
            }

            // Draw true 3D perspective cube
            COLORREF cubeColor = RGB(
                static_cast<BYTE>((frame * 17) & 0xFF),
                static_cast<BYTE>((frame * 9 + 100) & 0xFF),
                static_cast<BYTE>((255 - ((frame * 13) & 0xFF)))
            );
            DrawBouncing3DCube(
                hdcScreen,
                cubeX,
                cubeY,
                cubeRadius,
                2.4f,
                3.2f,
                ax,
                ay,
                az,
                cubeColor
            );

            ReleaseDC(nullptr, hdcScreen);
        }

        ++frame;
        Sleep(45);
    }

    localStop.store(true);
    if (audioThread.joinable()) {
        audioThread.join();
    }

    InvalidateRect(nullptr, nullptr, TRUE);
}