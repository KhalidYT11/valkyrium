#include "payload1.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <thread>
#include <cstdlib>
#include <ctime>

#pragma comment(lib, "winmm.lib")

namespace {
    BYTE EvalBytebeat(DWORD t) {
        return static_cast<BYTE>(((t * ((t >> 12 | t >> 8) & 63 & t >> 4)) | (t >> 3)) & 0xFF);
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

    void InvertRegionNotSrcCopy(HDC hdcScreen, HDC hdcMem, HBITMAP hMemBmp, int maxBmpW, int maxBmpH, int x, int y, int w, int h) {
        if (!hdcScreen || !hdcMem || !hMemBmp || w <= 0 || h <= 0) {
            return;
        }
        if (w > maxBmpW) w = maxBmpW;
        if (h > maxBmpH) h = maxBmpH;

        HGDIOBJ oldBmp = SelectObject(hdcMem, hMemBmp);
        // Copy live screen pixels into offscreen buffer, then write back bitwise-inverted (~pixel)
        if (BitBlt(hdcMem, 0, 0, w, h, hdcScreen, x, y, SRCCOPY)) {
            BitBlt(hdcScreen, x, y, w, h, hdcMem, 0, 0, NOTSRCCOPY);
        }
        SelectObject(hdcMem, oldBmp);
    }

    void PlayBytebeatUntilStopped(const std::atomic<bool>* stopFlag, const std::atomic<bool>& localStop) {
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
                    buffers[nextIdx][s] = EvalBytebeat(t);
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

void runpayload1(const std::atomic<bool>* stopFlag) {
    srand(static_cast<unsigned int>(time(nullptr)));

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (screenW <= 64 || screenH <= 64) {
        return;
    }

    HDC hdcInit = GetDC(nullptr);
    if (!hdcInit) {
        return;
    }

    HDC hdcMem = CreateCompatibleDC(hdcInit);
    HBITMAP hMemBmp = CreateCompatibleBitmap(hdcInit, screenW, screenH);
    ReleaseDC(nullptr, hdcInit);

    if (!hdcMem || !hMemBmp) {
        if (hMemBmp) DeleteObject(hMemBmp);
        if (hdcMem) DeleteDC(hdcMem);
        return;
    }

    std::atomic<bool> localStop{ false };
    std::thread audioThread(PlayBytebeatUntilStopped, stopFlag, std::ref(localStop));

    while (!ShouldStop(stopFlag)) {
        HDC hdcScreen = GetDC(nullptr);
        if (hdcScreen) {
            // 1. Horizontal scan-line color negatives
            int bandCount = 4 + (rand() % 5);
            for (int b = 0; b < bandCount; ++b) {
                int bandH = ClampInt(12 + (rand() % 32), 1, screenH);
                int maxY = (screenH > bandH) ? (screenH - bandH) : 0;
                int y = (maxY > 0) ? (rand() % (maxY + 1)) : 0;
                InvertRegionNotSrcCopy(hdcScreen, hdcMem, hMemBmp, screenW, screenH, 0, y, screenW, bandH);
            }

            // 2. Rectangular negative blocks across the screen
            int rectCount = 2 + (rand() % 4);
            for (int r = 0; r < rectCount; ++r) {
                int w = ClampInt(160 + (rand() % 340), 1, screenW);
                int h = ClampInt(40 + (rand() % 130), 1, screenH);
                int maxX = screenW - w;
                int maxY = screenH - h;
                int x = (maxX > 0) ? (rand() % (maxX + 1)) : 0;
                int y = (maxY > 0) ? (rand() % (maxY + 1)) : 0;

                InvertRegionNotSrcCopy(hdcScreen, hdcMem, hMemBmp, screenW, screenH, x, y, w, h);
            }

            ReleaseDC(nullptr, hdcScreen);
        }

        Sleep(70);
    }

    localStop.store(true);
    if (audioThread.joinable()) {
        audioThread.join();
    }

    DeleteObject(hMemBmp);
    DeleteDC(hdcMem);
    InvalidateRect(nullptr, nullptr, TRUE);
}