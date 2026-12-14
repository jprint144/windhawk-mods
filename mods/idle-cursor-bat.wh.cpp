// ==WindhawkMod==
// @id              idle-cursor-bat
// @name            Idle Cursor - Smooth Flying Bat
// @description     Smooth animated white bat replaces idle cursor
// @version         1.6
// @author          jprint144
// @github          https://github.com/jprint144
// @include         explorer.exe
// @compilerOptions -lgdi32 -luser32 -lgdiplus
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Idle Cursor - Smooth Flying Bat

Displays an animated white bat with a black outline when the mouse is idle.
Move the mouse or click to dismiss it. Press Win+Alt+B to toggle animation.

Settings include idle timeout, size, speed, wing movement, floating height,
outline, opacity, frame rate, fullscreen detection and seven optional random emotes.

## Cursor safety
The original cursor remains visible by default. Enable Hide Original Cursor
to replace standard system cursors with transparent ones while idle.
This optional feature changes system-wide cursors and may not restore them
if Explorer crashes. If that happens, open Windows Mouse Properties,
select the Pointers tab and reapply your cursor scheme.

Developed with AI assistance.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- enabled: true
  $name: Enable Animation

- idleSeconds: 5
  $name: Idle Timeout (seconds)

- batSize: 48
  $name: Bat Size (pixels)

- animationSpeed: 100
  $name: Animation Speed (%)

- floatingHeight: 4
  $name: Floating Height (pixels)

- outlineWidth: 2
  $name: Outline Thickness (pixels)

- randomEmotes: true
  $name: Enable Random Emotes
- emoteIntervalMin: 5
  $name: Minimum Emote Interval (seconds)
- emoteIntervalMax: 15
  $name: Maximum Emote Interval (seconds)
- wink: true
  $name: Wink Animation
- sleepy: true
  $name: Sleepy Animation
- dizzy: true
  $name: Dizzy Animation
- hanging: true
  $name: Hanging Animation
- surprised: true
  $name: Surprised Animation
- happy: true
  $name: Happy Animation
- curious: true
  $name: Curious Animation

- wingMovement: 70
  $name: Wing Movement (%)

- opacity: 100
  $name: Opacity (%)

- maxFps: 60
  $name: Maximum FPS

- hideOriginalCursor: false
  $name: Hide Original Cursor

- pauseInFullscreen: true
  $name: Pause in Fullscreen
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <atomic>
#include <random>

using namespace Gdiplus;

// =====================================
// GLOBAL VARIABLES
// =====================================

static std::atomic<bool> running{false};
static std::atomic<bool> enabled{true};

static std::atomic<int> idleSeconds{5};
static std::atomic<int> batSize{48};
static std::atomic<int> animationSpeed{100};
static std::atomic<int> floatingHeight{4};
static std::atomic<int> outlineWidth{2};
static std::atomic<int> wingMovement{70};
static std::atomic<int> opacity{100};
static std::atomic<int> maxFps{60};

static std::atomic<bool> hideOriginalCursor{false};
static std::atomic<bool> pauseInFullscreen{true};

static std::atomic<bool> randomEmotes{true};
static std::atomic<int> emoteMin{5}, emoteMax{15};
static std::atomic<bool> emoteEnabled[7] = {true,true,true,true,true,true,true};
static HANDLE workerThread = nullptr;
static ULONG_PTR gdiplusToken = 0;

static bool cursorHidden = false;

constexpr double PI = 3.141592653589793;

// =====================================
// SETTINGS
// =====================================

int ClampValue(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

void LoadSettings() {
    randomEmotes = Wh_GetIntSetting(L"randomEmotes") != 0;
    emoteMin = ClampValue(Wh_GetIntSetting(L"emoteIntervalMin"), 1, 120);
    emoteMax = ClampValue(Wh_GetIntSetting(L"emoteIntervalMax"), 1, 120);
    emoteEnabled[0] = Wh_GetIntSetting(L"wink") != 0;
    emoteEnabled[1] = Wh_GetIntSetting(L"sleepy") != 0;
    emoteEnabled[2] = Wh_GetIntSetting(L"dizzy") != 0;
    emoteEnabled[3] = Wh_GetIntSetting(L"hanging") != 0;
    emoteEnabled[4] = Wh_GetIntSetting(L"surprised") != 0;
    emoteEnabled[5] = Wh_GetIntSetting(L"happy") != 0;
    emoteEnabled[6] = Wh_GetIntSetting(L"curious") != 0;

    enabled =
        Wh_GetIntSetting(L"enabled") != 0;

    idleSeconds = ClampValue(
        Wh_GetIntSetting(L"idleSeconds"),
        1, 3600
    );

    batSize = ClampValue(
        Wh_GetIntSetting(L"batSize"),
        24, 160
    );

    animationSpeed = ClampValue(
        Wh_GetIntSetting(L"animationSpeed"),
        10, 300
    );

    floatingHeight = ClampValue(
        Wh_GetIntSetting(L"floatingHeight"),
        0, 30
    );

    outlineWidth = ClampValue(
        Wh_GetIntSetting(L"outlineWidth"),
        1, 5
    );

    wingMovement = ClampValue(
        Wh_GetIntSetting(L"wingMovement"),
        0, 100
    );

    opacity = ClampValue(
        Wh_GetIntSetting(L"opacity"),
        10, 100
    );

    maxFps = ClampValue(
        Wh_GetIntSetting(L"maxFps"),
        15, 120
    );

    hideOriginalCursor =
        Wh_GetIntSetting(
            L"hideOriginalCursor"
        ) != 0;

    pauseInFullscreen =
        Wh_GetIntSetting(
            L"pauseInFullscreen"
        ) != 0;
}

// =====================================
// TRANSPARENT CURSOR
// =====================================

HCURSOR CreateTransparentCursor() {

    BYTE andMask[128];
    BYTE xorMask[128];

    FillMemory(
        andMask,
        sizeof(andMask),
        0xFF
    );

    ZeroMemory(
        xorMask,
        sizeof(xorMask)
    );

    return CreateCursor(
        GetModuleHandleW(nullptr),
        0, 0,
        32, 32,
        andMask,
        xorMask
    );
}

// =====================================
// HIDE ORIGINAL CURSOR
// =====================================

void HideOriginalCursor() {

    if (cursorHidden)
        return;

    const DWORD cursorIds[] = {

        32512, 32513, 32514,
        32515, 32516,
        32642, 32643, 32644,
        32645, 32646,
        32648, 32649,
        32650, 32651
    };

    for (DWORD id : cursorIds) {

        HCURSOR cursor =
            CreateTransparentCursor();

        if (cursor) {

            if (SetSystemCursor(cursor, id)) {

                cursorHidden = true;

            } else {

                DestroyCursor(cursor);
            }
        }
    }
}

// =====================================
// RESTORE ORIGINAL CURSOR
// =====================================

void RestoreOriginalCursor() {

    if (!cursorHidden)
        return;

    if (SystemParametersInfoW(
        SPI_SETCURSORS,
        0,
        nullptr,
        0
    )) {

        cursorHidden = false;
    }
}

// =====================================
// FULLSCREEN DETECTION
// =====================================

bool IsFullscreen() {

    HWND hwnd = GetForegroundWindow();

    if (!hwnd ||
        hwnd == GetDesktopWindow() ||
        hwnd == GetShellWindow()) {

        return false;
    }

    wchar_t cls[128] = {};

    GetClassNameW(hwnd, cls, 128);

    if (
        lstrcmpW(cls, L"Progman") == 0 ||
        lstrcmpW(cls, L"WorkerW") == 0 ||
        lstrcmpW(cls, L"Shell_TrayWnd") == 0
    ) {

        return false;
    }

    RECT rect;

    if (!GetWindowRect(hwnd, &rect))
        return false;

    MONITORINFO mi = {};

    mi.cbSize = sizeof(mi);

    if (!GetMonitorInfoW(

        MonitorFromWindow(
            hwnd,
            MONITOR_DEFAULTTONEAREST
        ),

        &mi

    )) {

        return false;
    }

    return

        rect.left <= mi.rcMonitor.left &&

        rect.top <= mi.rcMonitor.top &&

        rect.right >= mi.rcMonitor.right &&

        rect.bottom >= mi.rcMonitor.bottom;
}

// =====================================
// SMOOTH BAT DRAWING
// =====================================

void DrawBat(
    Graphics& g,
    int size,
    double phase,
    int emote,
    double progress
) {

    g.SetSmoothingMode(
        SmoothingModeAntiAlias
    );

    g.SetPixelOffsetMode(
        PixelOffsetModeHighQuality
    );

    g.SetCompositingQuality(
        CompositingQualityHighQuality
    );

    g.ScaleTransform(
        size / 100.0f,
        size / 100.0f
    );

    const float p = static_cast<float>(progress);
    const float blend = std::sin(static_cast<float>(PI) * p);
    float angle = 0.0f;
    if (emote == 2) angle = 360.0f * p;
    if (emote == 3) angle = 180.0f * (p < 0.25f ? p*4 : p > 0.75f ? (1-p)*4 : 1);
    if (emote == 6) angle = 18.0f * blend * std::sin(p * 12.56f);
    g.TranslateTransform(50.0f, 50.0f);
    g.RotateTransform(angle);
    if (emote == 2 || emote == 3) g.ScaleTransform(1.0f-0.25f*blend, 1.0f-0.25f*blend);
    g.TranslateTransform(-50.0f, -50.0f);
    if (emote == 4) g.TranslateTransform(0.0f, -6.0f*blend);
    // Natural wing animation

    float flap = static_cast<float>(

        std::sin(phase) *

        18.0 *

        wingMovement.load() / 100.0
    );

    float spread = static_cast<float>(

        1.0 -

        0.18 *

        (1.0 - std::cos(phase)) *

        wingMovement.load() / 100.0
    );

    if (emote == 1 || emote == 3) { flap *= 1.0f-0.85f*blend; spread *= 1.0f-0.45f*blend; }
    if (emote == 4) { flap *= 1.0f-blend; spread += (1.0f-spread)*blend; }
    if (emote == 5) flap *= 1.0f+0.25f*blend;
    auto WingX = [&](float x) -> float {

        return 50.0f +

            (x - 50.0f) * spread;
    };

    GraphicsPath path;

    // =================================
    // FIXED BEZIER HELPER
    // =================================

    auto Bezier = [&](

        float x1, float y1,

        float x2, float y2,

        float x3, float y3,

        float x4, float y4

    ) {

        path.AddBezier(

            PointF(x1, y1),

            PointF(x2, y2),

            PointF(x3, y3),

            PointF(x4, y4)
        );
    };

    auto Line = [&](

        float x1, float y1,

        float x2, float y2

    ) {

        path.AddLine(

            PointF(x1, y1),

            PointF(x2, y2)
        );
    };

    path.StartFigure();

    // =================================
    // LEFT WING
    // =================================

    Bezier(

        WingX(3), 62 + flap,

        WingX(6), 40 + flap,

        WingX(18), 24 + flap,

        WingX(22), 20 + flap
    );

    Bezier(

        WingX(22), 20 + flap,

        WingX(28), 34 + flap,

        WingX(35), 43,

        41, 45
    );

    // =================================
    // LEFT EAR
    // =================================

    Line(
        41, 45,
        45, 31
    );

    Line(
        45, 31,
        48, 37
    );

    // =================================
    // HEAD
    // =================================

    Bezier(

        48, 37,

        49, 36,

        51, 36,

        52, 37
    );

    // =================================
    // RIGHT EAR
    // =================================

    Line(
        52, 37,
        55, 31
    );

    Line(
        55, 31,
        59, 45
    );

    // =================================
    // RIGHT WING
    // =================================

    Bezier(

        59, 45,

        WingX(65), 43,

        WingX(72), 34 + flap,

        WingX(78), 20 + flap
    );

    Bezier(

        WingX(78), 20 + flap,

        WingX(82), 24 + flap,

        WingX(94), 40 + flap,

        WingX(97), 62 + flap
    );

    // =================================
    // RIGHT WING CURVES
    // =================================

    Bezier(

        WingX(97), 62 + flap,

        WingX(91), 56 + flap,

        WingX(85), 55 + flap,

        WingX(80), 62 + flap * 0.7f
    );

    Bezier(

        WingX(80), 62 + flap * 0.7f,

        WingX(74), 58 + flap * 0.5f,

        WingX(69), 59,

        WingX(66), 66
    );

    Bezier(

        WingX(66), 66,

        60, 62,

        54, 65,

        50, 73
    );

    // =================================
    // LEFT WING CURVES
    // =================================

    Bezier(

        50, 73,

        46, 65,

        40, 62,

        WingX(34), 66
    );

    Bezier(

        WingX(34), 66,

        WingX(31), 59,

        WingX(26), 58 + flap * 0.5f,

        WingX(20), 62 + flap * 0.7f
    );

    Bezier(

        WingX(20), 62 + flap * 0.7f,

        WingX(15), 55 + flap,

        WingX(9), 56 + flap,

        WingX(3), 62 + flap
    );

    path.CloseFigure();

    // =================================
    // WHITE FILL
    // =================================

    SolidBrush white(

        Color(
            255,
            255,
            255,
            255
        )
    );

    // =================================
    // BLACK OUTLINE
    // =================================

    Pen outline(

        Color(
            255,
            0,
            0,
            0
        ),

        static_cast<REAL>(
            outlineWidth.load() * 100.0f / size
        )
    );

    outline.SetLineJoin(
        LineJoinRound
    );

    outline.SetStartCap(
        LineCapRound
    );

    outline.SetEndCap(
        LineCapRound
    );

    g.FillPath(
        &white,
        &path
    );

    g.DrawPath(
        &outline,
        &path
    );

    // =================================
    // BLACK EYES
    // =================================

    SolidBrush eyes(

        Color(
            255,
            0,
            0,
            0
        )
    );

    float leftH = 3.5f, rightH = 3.5f, eyeW = 3.5f;
    if (emote == 0) leftH -= 3.0f*blend;
    if (emote == 1 || emote == 3 || emote == 5) leftH = rightH = 3.5f-2.8f*blend;
    if (emote == 4) { leftH = rightH = eyeW = 3.5f+1.5f*blend; }
    g.FillEllipse(&eyes, 46.25f-eyeW/2, 42.75f-leftH/2, eyeW, leftH);
    g.FillEllipse(&eyes, 53.75f-eyeW/2, 42.75f-rightH/2, eyeW, rightH);

}

// =====================================
// ALPHA TRANSPARENT RENDERING
// =====================================

bool RenderBat(

    HWND hwnd,

    int x,

    int y,

    int size,

    double phase,
    int emote,
    double progress

) {

    HDC screenDC = GetDC(nullptr);

    if (!screenDC)
        return false;

    HDC memDC =
        CreateCompatibleDC(screenDC);

    if (!memDC) {

        ReleaseDC(nullptr, screenDC);

        return false;
    }

    BITMAPINFO bmi = {};

    bmi.bmiHeader.biSize =
        sizeof(BITMAPINFOHEADER);

    bmi.bmiHeader.biWidth = size;

    bmi.bmiHeader.biHeight = -size;

    bmi.bmiHeader.biPlanes = 1;

    bmi.bmiHeader.biBitCount = 32;

    bmi.bmiHeader.biCompression = BI_RGB;

    void* pixels = nullptr;

    HBITMAP bitmap = CreateDIBSection(

        screenDC,

        &bmi,

        DIB_RGB_COLORS,

        &pixels,

        nullptr,

        0
    );

    if (!bitmap || !pixels) {

        if (bitmap)
            DeleteObject(bitmap);

        DeleteDC(memDC);

        ReleaseDC(nullptr, screenDC);

        return false;
    }

    ZeroMemory(

        pixels,

        size * size * 4
    );

    HGDIOBJ oldBitmap =
        SelectObject(memDC, bitmap);

    {

        Bitmap image(

            size,

            size,

            size * 4,

            PixelFormat32bppPARGB,

            static_cast<BYTE*>(pixels)
        );

        Graphics g(&image);

        g.Clear(
            Color(0, 0, 0, 0)
        );

        DrawBat(
            g,
            size,
            phase, emote, progress
        );

        g.Flush(
            FlushIntentionSync
        );
    }

    POINT destination = {
        x, y
    };

    POINT source = {
        0, 0
    };

    SIZE dimensions = {
        size, size
    };

    BLENDFUNCTION blend = {};

    blend.BlendOp =
        AC_SRC_OVER;

    blend.SourceConstantAlpha =
        static_cast<BYTE>(

            opacity.load() * 255 / 100
        );

    blend.AlphaFormat =
        AC_SRC_ALPHA;

    BOOL result = UpdateLayeredWindow(

        hwnd,

        screenDC,

        &destination,

        &dimensions,

        memDC,

        &source,

        0,

        &blend,

        ULW_ALPHA
    );

    SelectObject(
        memDC,
        oldBitmap
    );

    DeleteObject(bitmap);

    DeleteDC(memDC);

    ReleaseDC(
        nullptr,
        screenDC
    );

    return result != FALSE;
}

// =====================================
// WINDOW PROCEDURE
// =====================================

LRESULT CALLBACK BatWindowProc(

    HWND hwnd,

    UINT msg,

    WPARAM wp,

    LPARAM lp

) {

    switch (msg) {

    case WM_NCHITTEST:

        return HTTRANSPARENT;

    case WM_MOUSEACTIVATE:

        return MA_NOACTIVATE;

    case WM_HOTKEY:

        enabled = !enabled.load();

        if (!enabled.load()) {

            RestoreOriginalCursor();

            ShowWindow(
                hwnd,
                SW_HIDE
            );
        }

        return 0;

    case WM_ERASEBKGND:

        return 1;
    }

    return DefWindowProcW(

        hwnd,

        msg,

        wp,

        lp
    );
}

// =====================================
// ANIMATION THREAD
// =====================================

DWORD WINAPI BatThread(LPVOID) {

    HINSTANCE instance =
        GetModuleHandleW(nullptr);

    WNDCLASSW wc = {};

    wc.hInstance = instance;

    wc.lpfnWndProc =
        BatWindowProc;

    wc.lpszClassName =
        L"WindhawkSmoothFlyingBat";

    if (!RegisterClassW(&wc)) {

        Wh_Log(
            L"Window registration failed"
        );

        return 0;
    }

    HWND hwnd = CreateWindowExW(

        WS_EX_LAYERED |

        WS_EX_TRANSPARENT |

        WS_EX_TOPMOST |

        WS_EX_TOOLWINDOW |

        WS_EX_NOACTIVATE,

        wc.lpszClassName,

        L"Smooth Flying Bat",

        WS_POPUP,

        0, 0,

        48, 48,

        nullptr,

        nullptr,

        instance,

        nullptr
    );

    if (!hwnd) {

        UnregisterClassW(

            wc.lpszClassName,

            instance
        );

        return 0;
    }

    // =================================
    // HOTKEY WIN + ALT + B
    // =================================

    if (!RegisterHotKey(

        hwnd,

        1,

        MOD_WIN |

        MOD_ALT |

        MOD_NOREPEAT,

        'B'

    )) {

        Wh_Log(
            L"Hotkey unavailable"
        );
    }

    POINT lastPos = {};

    GetCursorPos(&lastPos);

    ULONGLONG lastMovement =
        GetTickCount64();

    ULONGLONG animationStart =
        GetTickCount64();

    bool visible = false;

    // =================================
    // MAIN ANIMATION LOOP
    // =================================

    while (running.load()) {

        MSG msg;

        while (PeekMessageW(

            &msg,

            nullptr,

            0, 0,

            PM_REMOVE

        )) {

            TranslateMessage(&msg);

            DispatchMessageW(&msg);
        }

        POINT cursor = {};

        if (!GetCursorPos(&cursor)) {

            RestoreOriginalCursor();

            ShowWindow(
                hwnd,
                SW_HIDE
            );

            visible = false;

            Sleep(50);

            continue;
        }

        ULONGLONG now =
            GetTickCount64();

        // Mouse movement detection

        bool moved =

            cursor.x != lastPos.x ||

            cursor.y != lastPos.y;

        // Mouse click detection

        bool clicked =

            (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ||

            (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ||

            (GetAsyncKeyState(VK_MBUTTON) & 0x8000) ||

            (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) ||

            (GetAsyncKeyState(VK_XBUTTON2) & 0x8000);

        if (moved || clicked) {

            lastMovement = now;

            lastPos = cursor;

            RestoreOriginalCursor();

            if (visible) {

                ShowWindow(

                    hwnd,

                    SW_HIDE
                );

                visible = false;
            }
        }

        // Idle detection

        bool idle =

            now - lastMovement >=

            static_cast<ULONGLONG>(

                idleSeconds.load()

            ) * 1000;

        bool show =

            enabled.load() &&

            idle &&

            !(

                pauseInFullscreen.load() &&

                IsFullscreen()
            );

        // =================================
        // SHOW BAT
        // =================================

        if (show) {

            static std::mt19937 rng(GetTickCount());
            static double nextEmote = 0, emoteStart = 0;
            static int currentEmote = -1;
            auto interval = [&]() { int lo = emoteMin.load(), hi = emoteMax.load(); return std::uniform_real_distribution<double>(lo, hi < lo ? lo : hi)(rng); };
            if (!visible) {
                animationStart = now;
                currentEmote = -1;
                nextEmote = interval();
            }

            double elapsed =

                (now - animationStart) /

                1000.0;

            const double durations[] = {1,3,2,4,1,2,3};
            if (!randomEmotes.load()) { currentEmote = -1; nextEmote = elapsed + interval(); }
            if (currentEmote >= 0 && (!emoteEnabled[currentEmote].load() || elapsed-emoteStart >= durations[currentEmote])) { currentEmote = -1; nextEmote = elapsed + interval(); }
            if (randomEmotes.load() && currentEmote < 0 && elapsed >= nextEmote) {
                int choices[7], count = 0;
                for (int i=0;i<7;i++) if (emoteEnabled[i].load()) choices[count++] = i;
                if (count) { currentEmote = choices[std::uniform_int_distribution<int>(0,count-1)(rng)]; emoteStart = elapsed; }
                else nextEmote = elapsed + interval();
            }
            double progress = currentEmote < 0 ? 0 : (elapsed-emoteStart)/durations[currentEmote];
            double speed =

                animationSpeed.load() /

                100.0;

            double phase =

                elapsed *

                2.0 *

                PI *

                2.8 *

                speed;

            // Natural floating motion

            int floating = static_cast<int>(

                std::sin(phase * 0.5) *

                floatingHeight.load()
            );

            int size =
                batSize.load();

            int x =

                cursor.x -

                size / 2;

            int y =

                cursor.y -

                size / 2 +

                floating;

            if (RenderBat(

                hwnd,

                x,

                y,

                size,

                phase, currentEmote, progress

            )) {

                if (!visible) {

                    SetWindowPos(

                        hwnd,

                        HWND_TOPMOST,

                        0, 0,

                        0, 0,

                        SWP_NOMOVE |

                        SWP_NOSIZE |

                        SWP_NOACTIVATE |

                        SWP_SHOWWINDOW
                    );

                    visible = true;
                }

                if (hideOriginalCursor.load()) {

                    HideOriginalCursor();

                } else {

                    RestoreOriginalCursor();
                }

            } else {

                RestoreOriginalCursor();

                ShowWindow(

                    hwnd,

                    SW_HIDE
                );

                visible = false;
            }

        } else {

            RestoreOriginalCursor();

            if (visible) {

                ShowWindow(

                    hwnd,

                    SW_HIDE
                );

                visible = false;
            }
        }

        Sleep(

            visible ?

            1000 / maxFps.load() :

            15
        );
    }

    // =================================
    // CLEANUP
    // =================================

    RestoreOriginalCursor();

    UnregisterHotKey(

        hwnd,

        1
    );

    DestroyWindow(hwnd);

    UnregisterClassW(

        wc.lpszClassName,

        instance
    );

    return 0;
}

// =====================================
// WINDHAWK INITIALIZATION
// =====================================

BOOL Wh_ModInit() {

    LoadSettings();

    GdiplusStartupInput startupInput;

    if (GdiplusStartup(

        &gdiplusToken,

        &startupInput,

        nullptr

    ) != Ok) {

        Wh_Log(
            L"GDI+ initialization failed"
        );

        return FALSE;
    }

    running = true;

    workerThread = CreateThread(

        nullptr,

        0,

        BatThread,

        nullptr,

        0,

        nullptr
    );

    if (!workerThread) {

        running = false;

        GdiplusShutdown(gdiplusToken);

        gdiplusToken = 0;

        return FALSE;
    }

    Wh_Log(
        L"Smooth Flying Bat v1.5 initialized"
    );

    return TRUE;
}

// =====================================
// WINDHAWK UNINITIALIZATION
// =====================================

void Wh_ModUninit() {

    running = false;

    if (workerThread) {

        WaitForSingleObject(

            workerThread,

            INFINITE
        );

        CloseHandle(workerThread);

        workerThread = nullptr;
    }

    RestoreOriginalCursor();

    if (gdiplusToken) {

        GdiplusShutdown(gdiplusToken);

        gdiplusToken = 0;
    }
}

// =====================================
// SETTINGS CHANGED
// =====================================

void Wh_ModSettingsChanged() {

    LoadSettings();
}