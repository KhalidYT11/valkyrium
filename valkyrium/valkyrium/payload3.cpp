#include "payload3.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <thread>
#include <cmath>
#include <cstdlib>
#include <ctime>

#pragma comment(lib, "winmm.lib")

namespace {
    struct FastWindow {
        HWND hwnd = nullptr;
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        int w = 190;
        int h = 68;
    };

    struct Vec3 {
        float x;
        float y;
        float z;
    };

    BYTE EvalBytebeat3(DWORD t) {
        DWORD v = ((t * ((t >> 8 | t >> 5) & 31)) ^ (t >> 2)) + ((t * 5) & (t >> 6)) ^ ((t >> 1) * 7);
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

    void PumpThreadMessages() {
        MSG msg = {};
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }

    LRESULT CALLBACK GetRektWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            HBRUSH hBg = CreateSolidBrush(RGB(20, 20, 30));
            if (hBg) {
                FillRect(hdc, &rc, hBg);
                DeleteObject(hBg);
            }

            HBRUSH hBorder = CreateSolidBrush(RGB(255, 50, 80));
            if (hBorder) {
                FrameRect(hdc, &rc, hBorder);
                DeleteObject(hBorder);
            }

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 80, 90));
            DrawTextA(hdc, "get rekt", -1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER);

            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            return 0;
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        }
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

    void DrawRgbShiftSlice(
        HDC hdcScreen,
        HDC hdcMem,
        HBITMAP hMemBmp,
        int maxBmpW,
        int maxBmpH,
        int x,
        int y,
        int w,
        int h,
        int shiftX,
        int shiftY,
        COLORREF tintColor
    ) {
        if (!hdcScreen || !hdcMem || !hMemBmp || w <= 0 || h <= 0) {
            return;
        }
        if (w > maxBmpW) w = maxBmpW;
        if (h > maxBmpH) h = maxBmpH;

        int dstX = ClampInt(x + shiftX, 0, maxBmpW - 1);
        int dstY = ClampInt(y + shiftY, 0, maxBmpH - 1);
        int copyW = ClampInt(w, 1, maxBmpW - dstX);
        int copyH = ClampInt(h, 1, maxBmpH - dstY);

        HGDIOBJ oldBmp = SelectObject(hdcMem, hMemBmp);
        if (BitBlt(hdcMem, 0, 0, copyW, copyH, hdcScreen, x, y, SRCCOPY)) {
            BitBlt(hdcScreen, dstX, dstY, copyW, copyH, hdcMem, 0, 0, SRCINVERT);

            HBRUSH hTint = CreateSolidBrush(tintColor);
            if (hTint) {
                RECT rcTint = { dstX, dstY, dstX + copyW, dstY + copyH };
                FrameRect(hdcScreen, &rcTint, hTint);
                DeleteObject(hTint);
            }
        }
        SelectObject(hdcMem, oldBmp);
    }

    Vec3 RotateXYZ(Vec3 v, float ax, float ay, float az) {
        float cosX = std::cos(ax), sinX = std::sin(ax);
        float y1 = v.y * cosX - v.z * sinX;
        float z1 = v.y * sinX + v.z * cosX;
        float x1 = v.x;

        float cosY = std::cos(ay), sinY = std::sin(ay);
        float x2 = x1 * cosY + z1 * sinY;
        float z2 = -x1 * sinY + z1 * cosY;
        float y2 = y1;

        float cosZ = std::cos(az), sinZ = std::sin(az);
        float x3 = x2 * cosZ - y2 * sinZ;
        float y3 = x2 * sinZ + y2 * cosZ;
        float z3 = z2;

        return { x3, y3, z3 };
    }

    void DrawSingleCubePass(
        HDC hdc,
        float cx,
        float cy,
        float scale,
        float fov,
        float viewerDist,
        float ax,
        float ay,
        float az,
        COLORREF color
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
            { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
            { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
            { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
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

        HPEN hPen = CreatePen(PS_SOLID, 2, color);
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

    // Draws 3D cube split across Red, Green, and Blue channels
    void DrawRgb3DCube(
        HDC hdc,
        float cx,
        float cy,
        float scale,
        float fov,
        float viewerDist,
        float ax,
        float ay,
        float az,
        int rgbOffset
    ) {
        DrawSingleCubePass(hdc, cx - rgbOffset, cy, scale, fov, viewerDist, ax, ay, az, RGB(255, 20, 40));
        DrawSingleCubePass(hdc, cx, cy - rgbOffset, scale, fov, viewerDist, ax + 0.04f, ay - 0.03f, az, RGB(20, 255, 90));
        DrawSingleCubePass(hdc, cx + rgbOffset, cy + rgbOffset, scale, fov, viewerDist, ax - 0.04f, ay + 0.03f, az, RGB(40, 120, 255));
    }

    // Draws Japanese "get lost" (うせろ) repeated across the screen at random angles/directions
    void DrawRepeatingJapaneseGetLost(HDC hdc, int screenW, int screenH, int frame) {
        // UTF-8 bytes for "うせろ" ("get lost"): E3 81 86 E3 81 9B E3 82 8D
        static const wchar_t kGetLostJp[] = L"\x3046\x305B\x308D";

        int angleDeg = ((frame * 37) + (rand() % 360)) % 360;
        int escapement = angleDeg * 10;

        LOGFONTW lf = {};
        lf.lfHeight = 38 + (rand() % 22);
        lf.lfWeight = FW_BOLD;
        lf.lfEscapement = escapement;
        lf.lfOrientation = escapement;
        lf.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(lf.lfFaceName, L"Yu Gothic UI");

        HFONT hFont = CreateFontIndirectW(&lf);
        if (!hFont) {
            return;
        }

        HGDIOBJ oldFont = SelectObject(hdc, hFont);
        SetBkMode(hdc, TRANSPARENT);

        const int repeats = 7 + (rand() % 6);
        for (int i = 0; i < repeats; ++i) {
            int tx = rand() % (screenW > 120 ? (screenW - 120) : 1);
            int ty = rand() % (screenH > 120 ? (screenH - 120) : 1);

            // Slight RGB ghosting on each repeated Japanese stamp
            SetTextColor(hdc, RGB(255, 30, 60));
            TextOutW(hdc, tx - 3, ty, kGetLostJp, 3);

            SetTextColor(hdc, RGB(30, 255, 140));
            TextOutW(hdc, tx + 3, ty, kGetLostJp, 3);

            SetTextColor(hdc, RGB(255, 255, 255));
            TextOutW(hdc, tx, ty, kGetLostJp, 3);
        }

        SelectObject(hdc, oldFont);
        DeleteObject(hFont);
    }

    void PlayBytebeat3UntilStopped(const std::atomic<bool>* stopFlag, const std::atomic<bool>& localStop) {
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
                    buffers[nextIdx][s] = EvalBytebeat3(t);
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

void runpayload3(const std::atomic<bool>* stopFlag) {
    srand(static_cast<unsigned int>(time(nullptr)));

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (screenW <= 64 || screenH <= 64) {
        return;
    }

    HINSTANCE hInst = GetModuleHandleA(nullptr);
    const char* kClassName = "GetRektFastWinClass3";

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.lpfnWndProc = GetRektWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorA(nullptr, MAKEINTRESOURCEA(32512));
    wc.lpszClassName = kClassName;
    RegisterClassExA(&wc);

    const int winCount = 5;
    FastWindow wins[5] = {};
    for (int i = 0; i < winCount; ++i) {
        wins[i].w = 190;
        wins[i].h = 68;
        wins[i].x = static_cast<float>(20 + (rand() % (screenW - wins[i].w - 40)));
        wins[i].y = static_cast<float>(20 + (rand() % (screenH - wins[i].h - 40)));
        wins[i].vx = static_cast<float>((rand() % 2 == 0 ? 1 : -1) * (30 + (rand() % 20)));
        wins[i].vy = static_cast<float>((rand() % 2 == 0 ? 1 : -1) * (24 + (rand() % 18)));

        wins[i].hwnd = CreateWindowExA(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kClassName,
            "get rekt",
            WS_POPUP | WS_VISIBLE,
            static_cast<int>(wins[i].x),
            static_cast<int>(wins[i].y),
            wins[i].w,
            wins[i].h,
            nullptr,
            nullptr,
            hInst,
            nullptr
        );

        if (wins[i].hwnd) {
            ShowWindow(wins[i].hwnd, SW_SHOWNOACTIVATE);
            UpdateWindow(wins[i].hwnd);
        }
    }

    PumpThreadMessages();

    float cubeX = static_cast<float>(screenW) * 0.5f;
    float cubeY = static_cast<float>(screenH) * 0.5f;
    float cubeVx = 14.0f;
    float cubeVy = 11.0f;
    const float cubeRadius = 95.0f;
    float ax = 0.0f, ay = 0.0f, az = 0.0f;

    HDC hdcInit = GetDC(nullptr);
    HDC hdcMem = hdcInit ? CreateCompatibleDC(hdcInit) : nullptr;
    HBITMAP hMemBmp = (hdcInit && hdcMem) ? CreateCompatibleBitmap(hdcInit, screenW, screenH) : nullptr;
    if (hdcInit) {
        ReleaseDC(nullptr, hdcInit);
    }

    std::atomic<bool> localStop{ false };
    std::thread audioThread(PlayBytebeat3UntilStopped, stopFlag, std::ref(localStop));

    int frame = 0;
    while (!ShouldStop(stopFlag)) {
        PumpThreadMessages();

        // 1. Move all 5 "get rekt" windows very fast and bounce off edges
        for (int i = 0; i < winCount; ++i) {
            wins[i].x += wins[i].vx;
            wins[i].y += wins[i].vy;

            if (wins[i].x < 0.0f) {
                wins[i].x = 0.0f;
                wins[i].vx = -wins[i].vx;
            }
            else if (wins[i].x + wins[i].w > static_cast<float>(screenW)) {
                wins[i].x = static_cast<float>(screenW - wins[i].w);
                wins[i].vx = -wins[i].vx;
            }

            if (wins[i].y < 0.0f) {
                wins[i].y = 0.0f;
                wins[i].vy = -wins[i].vy;
            }
            else if (wins[i].y + wins[i].h > static_cast<float>(screenH)) {
                wins[i].y = static_cast<float>(screenH - wins[i].h);
                wins[i].vy = -wins[i].vy;
            }

            if (wins[i].hwnd) {
                SetWindowPos(
                    wins[i].hwnd,
                    HWND_TOPMOST,
                    static_cast<int>(wins[i].x),
                    static_cast<int>(wins[i].y),
                    wins[i].w,
                    wins[i].h,
                    SWP_NOACTIVATE | SWP_SHOWWINDOW
                );
                InvalidateRect(wins[i].hwnd, nullptr, FALSE);
                UpdateWindow(wins[i].hwnd);
            }
        }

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

        ax += 0.11f;
        ay += 0.15f;
        az += 0.09f;

        // 3. Heavy RGB glitches, NOTSRCCOPY trails, RGB 3D cube, and Japanese "get lost" repeats
        HDC hdcScreen = GetDC(nullptr);
        if (hdcScreen) {
            if (hdcMem && hMemBmp) {
                // Moving horizontal invert trail
                int trailH = 42;
                int trailY = (frame * 34) % (screenH > trailH ? (screenH - trailH + 1) : 1);
                InvertRegionNotSrcCopy(hdcScreen, hdcMem, hMemBmp, screenW, screenH, 0, trailY, screenW, trailH);

                // Heavy RGB offset slices across the screen
                const int rgbSliceCount = 12 + (rand() % 9);
                for (int s = 0; s < rgbSliceCount; ++s) {
                    int sw = ClampInt(120 + (rand() % 380), 1, screenW);
                    int sh = ClampInt(8 + (rand() % 32), 1, screenH);
                    int sx = rand() % ((screenW - sw) + 1);
                    int sy = rand() % ((screenH - sh) + 1);
                    int dx = (rand() % 2 == 0 ? 1 : -1) * (10 + (rand() % 28));
                    int dy = (rand() % 3) - 1;

                    COLORREF tint = (s % 3 == 0) ? RGB(255, 30, 50)
                        : (s % 3 == 1) ? RGB(30, 255, 90)
                        : RGB(40, 120, 255);
                    DrawRgbShiftSlice(hdcScreen, hdcMem, hMemBmp, screenW, screenH, sx, sy, sw, sh, dx, dy, tint);
                }

                // Many extra inversion glitch bands and blocks
                int bandCount = 10 + (rand() % 8);
                for (int b = 0; b < bandCount; ++b) {
                    int bh = 5 + (rand() % 20);
                    int by = rand() % (screenH > bh ? (screenH - bh + 1) : 1);
                    InvertRegionNotSrcCopy(hdcScreen, hdcMem, hMemBmp, screenW, screenH, 0, by, screenW, bh);
                }

                int blockCount = 8 + (rand() % 7);
                for (int k = 0; k < blockCount; ++k) {
                    int bw = ClampInt(70 + (rand() % 260), 1, screenW);
                    int bh = ClampInt(20 + (rand() % 90), 1, screenH);
                    int bx = rand() % ((screenW - bw) + 1);
                    int by = rand() % ((screenH - bh) + 1);
                    InvertRegionNotSrcCopy(hdcScreen, hdcMem, hMemBmp, screenW, screenH, bx, by, bw, bh);
                }
            }

            // RGB-split 3D rotating & bouncing cube
            int rgbOffset = 6 + (frame % 10);
            DrawRgb3DCube(hdcScreen, cubeX, cubeY, cubeRadius, 2.4f, 3.2f, ax, ay, az, rgbOffset);

            // Repeating Japanese "get lost" (うせろ) at random angles/positions
            DrawRepeatingJapaneseGetLost(hdcScreen, screenW, screenH, frame);

            ReleaseDC(nullptr, hdcScreen);
        }

        ++frame;
        Sleep(20);
    }

    localStop.store(true);
    if (audioThread.joinable()) {
        audioThread.join();
    }

    for (int i = 0; i < winCount; ++i) {
        if (wins[i].hwnd) {
            DestroyWindow(wins[i].hwnd);
            wins[i].hwnd = nullptr;
        }
    }
    PumpThreadMessages();
    UnregisterClassA(kClassName, hInst);

    if (hMemBmp) DeleteObject(hMemBmp);
    if (hdcMem) DeleteDC(hdcMem);

    InvalidateRect(nullptr, nullptr, TRUE);
}