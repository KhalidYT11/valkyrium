#include "payload4.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <thread>
#include <cstdlib>
#include <ctime>

#pragma comment(lib, "winmm.lib")

namespace {
    BYTE EvalBytebeat4(DWORD t) {
        DWORD v = ((t * ((t >> 9 | t >> 4) & 63)) ^ (t >> 1)) + ((t >> 3) * 11);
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

    // Rolls a horizontal CRT tear band across the screen with a slight horizontal offset
    void DrawCrtHorizontalTear(
        HDC hdcScreen,
        HDC hdcMem,
        HBITMAP hMemBmp,
        int screenW,
        int screenH,
        int tearY,
        int tearH,
        int offsetX
    ) {
        if (!hdcScreen || !hdcMem || !hMemBmp || tearH <= 0 || tearY >= screenH) {
            return;
        }

        int y = ClampInt(tearY, 0, screenH - 1);
        int h = ClampInt(tearH, 1, screenH - y);
        int wrappedX = offsetX % screenW;
        if (wrappedX < 0) {
            wrappedX += screenW;
        }

        HGDIOBJ oldBmp = SelectObject(hdcMem, hMemBmp);
        if (BitBlt(hdcMem, 0, 0, screenW, h, hdcScreen, 0, y, SRCCOPY)) {
            // Right-shifted wrap segment
            if (wrappedX > 0) {
                BitBlt(hdcScreen, wrappedX, y, screenW - wrappedX, h, hdcMem, 0, 0, SRCCOPY);
                BitBlt(hdcScreen, 0, y, wrappedX, h, hdcMem, screenW - wrappedX, 0, NOTSRCCOPY);
            }
            else {
                BitBlt(hdcScreen, 0, y, screenW, h, hdcMem, 0, 0, NOTSRCCOPY);
            }
        }
        SelectObject(hdcMem, oldBmp);

        // Bright scanline seam along the top/bottom of the tear
        HPEN hTearPen = CreatePen(PS_SOLID, 2, RGB(180, 255, 220));
        if (hTearPen) {
            HGDIOBJ oldPen = SelectObject(hdcScreen, hTearPen);
            MoveToEx(hdcScreen, 0, y, nullptr);
            LineTo(hdcScreen, screenW, y);
            SelectObject(hdcScreen, oldPen);
            DeleteObject(hTearPen);
        }
    }

    // Draws dense static noise blocks with mixed RGB and inverted pixels
    void DrawStaticNoiseBlocks(
        HDC hdcScreen,
        HDC hdcMem,
        HBITMAP hMemBmp,
        int screenW,
        int screenH,
        int blockCount
    ) {
        if (!hdcScreen || blockCount <= 0) {
            return;
        }

        for (int i = 0; i < blockCount; ++i) {
            int bw = ClampInt(24 + (rand() % 96), 8, screenW);
            int bh = ClampInt(12 + (rand() % 48), 6, screenH);
            int bx = rand() % ((screenW - bw) + 1);
            int by = rand() % ((screenH - bh) + 1);

            if (hdcMem && hMemBmp && (i % 3 == 0)) {
                InvertRegionNotSrcCopy(hdcScreen, hdcMem, hMemBmp, screenW, screenH, bx, by, bw, bh);
            }
            else {
                COLORREF noiseColor = RGB(
                    static_cast<BYTE>(rand() & 0xFF),
                    static_cast<BYTE>(rand() & 0xFF),
                    static_cast<BYTE>(rand() & 0xFF)
                );
                HBRUSH hBrush = CreateSolidBrush(noiseColor);
                if (hBrush) {
                    RECT rc = { bx, by, bx + bw, by + bh };
                    FillRect(hdcScreen, &rc, hBrush);
                    DeleteObject(hBrush);
                }
            }
        }
    }

    void PlayBytebeat4UntilStopped(const std::atomic<bool>* stopFlag, const std::atomic<bool>& localStop) {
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
                    buffers[nextIdx][s] = EvalBytebeat4(t);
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

void runpayload4(const std::atomic<bool>* stopFlag) {
    srand(static_cast<unsigned int>(time(nullptr)));

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (screenW <= 64 || screenH <= 64) {
        return;
    }

    HDC hdcInit = GetDC(nullptr);
    HDC hdcMem = hdcInit ? CreateCompatibleDC(hdcInit) : nullptr;
    HBITMAP hMemBmp = (hdcInit && hdcMem) ? CreateCompatibleBitmap(hdcInit, screenW, screenH) : nullptr;
    if (hdcInit) {
        ReleaseDC(nullptr, hdcInit);
    }

    std::atomic<bool> localStop{ false };
    std::thread audioThread(PlayBytebeat4UntilStopped, stopFlag, std::ref(localStop));

    int frame = 0;
    float rollY = 0.0f;
    float rollSpeed = 24.0f;

    while (!ShouldStop(stopFlag)) {
        rollY += rollSpeed;
        if (rollY >= static_cast<float>(screenH)) {
            rollY = 0.0f;
        }

        int tearH = 44 + (rand() % 36);
        int offsetX = ((frame % 2 == 0) ? 1 : -1) * (18 + (rand() % 42));

        HDC hdcScreen = GetDC(nullptr);
        if (hdcScreen) {
            // 1. Rolling CRT horizontal tear band
            DrawCrtHorizontalTear(
                hdcScreen,
                hdcMem,
                hMemBmp,
                screenW,
                screenH,
                static_cast<int>(rollY),
                tearH,
                offsetX
            );

            // 2. Secondary jitter tear band
            int jitterY = rand() % (screenH > 20 ? (screenH - 20) : 1);
            int jitterOffset = (rand() % 2 == 0 ? 1 : -1) * (12 + (rand() % 35));
            DrawCrtHorizontalTear(
                hdcScreen,
                hdcMem,
                hMemBmp,
                screenW,
                screenH,
                jitterY,
                14 + (rand() % 18),
                jitterOffset
            );

            // 3. Static pixel/color noise blocks + NOTSRCCOPY cells
            int noiseBlocks = 14 + (rand() % 12);
            DrawStaticNoiseBlocks(hdcScreen, hdcMem, hMemBmp, screenW, screenH, noiseBlocks);

            // 4. Thin horizontal CRT scanlines
            int scanlineCount = 6 + (rand() % 6);
            for (int l = 0; l < scanlineCount; ++l) {
                int ly = rand() % screenH;
                InvertRegionNotSrcCopy(hdcScreen, hdcMem, hMemBmp, screenW, screenH, 0, ly, screenW, 3);
            }

            ReleaseDC(nullptr, hdcScreen);
        }

        ++frame;
        Sleep(24);
    }

    localStop.store(true);
    if (audioThread.joinable()) {
        audioThread.join();
    }

    if (hMemBmp) DeleteObject(hMemBmp);
    if (hdcMem) DeleteDC(hdcMem);

    InvalidateRect(nullptr, nullptr, TRUE);
}