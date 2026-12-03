#include "payload5.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <thread>
#include <cmath>
#include <cstdlib>
#include <ctime>

#pragma comment(lib, "winmm.lib")

namespace {
    BYTE EvalBytebeat5(DWORD t) {
        DWORD v = ((t * ((t >> 7 | t >> 3) & 31)) ^ (t >> 2)) + (((t >> 4) * 13) & (t >> 8));
        return static_cast<BYTE>(v & 0xFF);
    }

    int ClampInt(int val, int minVal, int maxVal) {
        if (val < minVal) return minVal;
        if (val > maxVal) return maxVal;
        return val;
    }

    bool ShouldStop(const std::atomic<bool>* stopFlag) {
        if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0) {
            return true;
        }
        return (stopFlag != nullptr && stopFlag->load());
    }

    void InvertRegionNotSrcCopy(
        HDC hdcScreen,
        HDC hdcMem,
        HBITMAP hMemBmp,
        int maxBmpW,
        int maxBmpH,
        int x,
        int y,
        int w,
        int h
    ) {
        if (!hdcScreen || !hdcMem || !hMemBmp || w <= 0 || h <= 0) {
            return;
        }
        if (w > maxBmpW) w = maxBmpW;
        if (h > maxBmpH) h = maxBmpH;

        HGDIOBJ oldBmp = SelectObject(hdcMem, hMemBmp);
        if (BitBlt(hdcMem, 0, 0, w, h, hdcScreen, x, y, SRCCOPY)) {
            BitBlt(hdcScreen, x, y, w, h, hdcMem, 0, 0, NOTSRCCOPY);
        }
        SelectObject(hdcMem, oldBmp);
    }

    // Captures a screen snapshot and draws a rotated, zoomed, and morphed parallelogram
    void DrawMorphRotateZoom(
        HDC hdcScreen,
        HDC hdcSnap,
        HBITMAP hSnapBmp,
        int screenW,
        int screenH,
        float angleRad,
        float zoom,
        float morphPhase,
        bool invertPass
    ) {
        if (!hdcScreen || !hdcSnap || !hSnapBmp) {
            return;
        }

        HGDIOBJ oldBmp = SelectObject(hdcSnap, hSnapBmp);
        if (!BitBlt(hdcSnap, 0, 0, screenW, screenH, hdcScreen, 0, 0, SRCCOPY)) {
            SelectObject(hdcSnap, oldBmp);
            return;
        }

        // Source rectangle zoomed around center
        float invZoom = (zoom > 0.25f) ? (1.0f / zoom) : 1.0f;
        int srcW = ClampInt(static_cast<int>(screenW * invZoom), 64, screenW);
        int srcH = ClampInt(static_cast<int>(screenH * invZoom), 64, screenH);
        int srcX = ClampInt((screenW - srcW) / 2, 0, screenW - srcW);
        int srcY = ClampInt((screenH - srcH) / 2, 0, screenH - srcH);

        // Morph skew offsets on top/bottom edges
        float skewX = std::sin(morphPhase) * 95.0f;
        float skewY = std::cos(morphPhase * 1.3f) * 55.0f;

        float cx = static_cast<float>(screenW) * 0.5f;
        float cy = static_cast<float>(screenH) * 0.5f;
        float halfW = static_cast<float>(screenW) * 0.44f;
        float halfH = static_cast<float>(screenH) * 0.44f;

        // 4 corners in local space with morph warp before rotation
        struct Pt2 { float x, y; };
        Pt2 localCorners[4] = {
            { -halfW + skewX, -halfH - skewY }, // Top-Left
            {  halfW + skewX, -halfH + skewY }, // Top-Right
            { -halfW - skewX,  halfH - skewY }  // Bottom-Left
        };

        float c = std::cos(angleRad);
        float s = std::sin(angleRad);

        // PlgBlt takes 3 destination points: Top-Left, Top-Right, Bottom-Left
        POINT destPlg[3] = {};
        for (int i = 0; i < 3; ++i) {
            float rx = localCorners[i].x * c - localCorners[i].y * s;
            float ry = localCorners[i].x * s + localCorners[i].y * c;
            destPlg[i].x = static_cast<LONG>(cx + rx);
            destPlg[i].y = static_cast<LONG>(cy + ry);
        }

        if (PlgBlt(hdcScreen, destPlg, hdcSnap, srcX, srcY, srcW, srcH, nullptr, 0, 0)) {
            if (invertPass) {
                int boxW = ClampInt(screenW / 3, 40, screenW);
                int boxH = ClampInt(screenH / 4, 30, screenH);
                int bx = ClampInt(static_cast<int>(cx - boxW / 2 + std::sin(morphPhase * 2.0f) * 140.0f), 0, screenW - boxW);
                int by = ClampInt(static_cast<int>(cy - boxH / 2 + std::cos(morphPhase * 2.0f) * 90.0f), 0, screenH - boxH);
                BitBlt(hdcScreen, bx, by, boxW, boxH, hdcSnap, bx, by, NOTSRCCOPY);
            }
        }

        SelectObject(hdcSnap, oldBmp);
    }

    // Adds glitchy horizontal slices and inverted blocks
    void DrawGlitchArtifacts(
        HDC hdcScreen,
        HDC hdcSnap,
        HBITMAP hSnapBmp,
        int screenW,
        int screenH
    ) {
        if (!hdcScreen || !hdcSnap || !hSnapBmp) {
            return;
        }

        HGDIOBJ oldBmp = SelectObject(hdcSnap, hSnapBmp);
        BitBlt(hdcSnap, 0, 0, screenW, screenH, hdcScreen, 0, 0, SRCCOPY);

        // Glitchy horizontal displacement + inversion slices
        const int sliceCount = 10 + (rand() % 8);
        for (int i = 0; i < sliceCount; ++i) {
            int sh = ClampInt(6 + (rand() % 24), 2, screenH);
            int sy = rand() % ((screenH - sh) + 1);
            int shiftX = (rand() % 2 == 0 ? 1 : -1) * (12 + (rand() % 48));
            int dstX = ClampInt(shiftX, 0, screenW - 1);
            int copyW = ClampInt(screenW - std::abs(shiftX), 16, screenW - dstX);

            if (i % 2 == 0) {
                BitBlt(hdcScreen, dstX, sy, copyW, sh, hdcSnap, ClampInt(-shiftX, 0, screenW - copyW), sy, SRCCOPY);
            }
            else {
                InvertRegionNotSrcCopy(hdcScreen, hdcSnap, hSnapBmp, screenW, screenH, 0, sy, screenW, sh);
            }
        }

        // Glitchy inverted/colored blocks
        const int blockCount = 6 + (rand() % 6);
        for (int b = 0; b < blockCount; ++b) {
            int bw = ClampInt(50 + (rand() % 220), 12, screenW);
            int bh = ClampInt(20 + (rand() % 85), 10, screenH);
            int bx = rand() % ((screenW - bw) + 1);
            int by = rand() % ((screenH - bh) + 1);

            if (b % 2 == 0) {
                InvertRegionNotSrcCopy(hdcScreen, hdcSnap, hSnapBmp, screenW, screenH, bx, by, bw, bh);
            }
            else {
                COLORREF c = RGB(
                    static_cast<BYTE>(rand() & 0xFF),
                    static_cast<BYTE>(rand() & 0xFF),
                    static_cast<BYTE>(rand() & 0xFF)
                );
                HBRUSH hBr = CreateSolidBrush(c);
                if (hBr) {
                    RECT rc = { bx, by, bx + bw, by + bh };
                    FrameRect(hdcScreen, &rc, hBr);
                    DeleteObject(hBr);
                }
            }
        }

        SelectObject(hdcSnap, oldBmp);
    }

    void PlayBytebeat5UntilStopped(const std::atomic<bool>* stopFlag, const std::atomic<bool>& localStop) {
        const DWORD sampleRate = 8000;
        const UINT bufferCount = 4;
        const DWORD chunkSamples = 256;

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
                    Sleep(4);
                    continue;
                }
                for (DWORD s = 0; s < chunkSamples; ++s, ++t) {
                    buffers[nextIdx][s] = EvalBytebeat5(t);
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

void runpayload5(const std::atomic<bool>* stopFlag) {
    srand(static_cast<unsigned int>(time(nullptr)));

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (screenW <= 64 || screenH <= 64) {
        return;
    }

    HDC hdcInit = GetDC(nullptr);
    HDC hdcSnap = hdcInit ? CreateCompatibleDC(hdcInit) : nullptr;
    HBITMAP hSnapBmp = (hdcInit && hdcSnap) ? CreateCompatibleBitmap(hdcInit, screenW, screenH) : nullptr;
    if (hdcInit) {
        ReleaseDC(nullptr, hdcInit);
    }

    std::atomic<bool> localStop{ false };
    std::thread audioThread(PlayBytebeat5UntilStopped, stopFlag, std::ref(localStop));

    int frame = 0;
    float angle = 0.0f;
    float morphPhase = 0.0f;

    while (!ShouldStop(stopFlag)) {
        angle += 0.09f;
        morphPhase += 0.16f;

        // Smooth zoom-in and zoom-out oscillation between ~0.65x and ~1.55x
        float zoom = 1.10f + 0.42f * std::sin(static_cast<float>(frame) * 0.12f);
        bool invertPass = (frame % 3 == 0);

        HDC hdcScreen = GetDC(nullptr);
        if (hdcScreen && hdcSnap && hSnapBmp) {
            DrawMorphRotateZoom(
                hdcScreen,
                hdcSnap,
                hSnapBmp,
                screenW,
                screenH,
                angle,
                zoom,
                morphPhase,
                invertPass
            );

            DrawGlitchArtifacts(hdcScreen, hdcSnap, hSnapBmp, screenW, screenH);
        }
        if (hdcScreen) {
            ReleaseDC(nullptr, hdcScreen);
        }

        ++frame;
        Sleep(24);
    }

    localStop.store(true);
    if (audioThread.joinable()) {
        audioThread.join();
    }

    if (hSnapBmp) DeleteObject(hSnapBmp);
    if (hdcSnap) DeleteDC(hdcSnap);

    InvalidateRect(nullptr, nullptr, TRUE);
}