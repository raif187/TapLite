// TapLite v1.3 - schlankes Win32-Werkzeug fuer autorisierte lokale UI-Tests.
// Simuliert logische Klickfolgen (KEIN echtes Multi-Touch) innerhalb eines
// vom Nutzer gewaehlten Bereichs eines einzelnen Zielfensters.
#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include "zufall.h"

// ---- GeoVex-Palette -------------------------------------------------------
#define CLR(r, g, b) RGB(r, g, b)
static const COLORREF cBg = CLR(0x0B, 0x11, 0x1B), cBg2 = CLR(0x11, 0x1B, 0x2B), cCard = CLR(0x16, 0x22, 0x33),
                      cMint = CLR(0x5E, 0xEA, 0xD4), cMint2 = CLR(0x2D, 0xD4, 0xBF), cLine = CLR(0x26, 0x38, 0x4A),
                      cText = CLR(0xE2, 0xE8, 0xF0), cMute = CLR(0x94, 0xA3, 0xB8), cOk = CLR(0x22, 0xC5, 0x5E),
                      cErr = CLR(0xEF, 0x44, 0x44), cKey = CLR(255, 0, 255);

enum { B_NONE = -1, B_RESEL, B_F1, B_F2, B_F3, B_F4, B_SLIDER, B_P0, B_P1, B_P2, B_P3, B_START, B_STOP, B_TOP, B_BROWSER, B_PAUSE, B_COUNT };
// Logische Koordinaten (360 x 552): links, oben, rechts, unten
static const int kBtn[B_COUNT][4] = {
    {236, 72, 328, 104}, {32, 150, 102, 178}, {106, 150, 176, 178}, {180, 150, 250, 178}, {254, 150, 324, 178},
    {32, 222, 328, 248}, {32, 256, 103, 286}, {107, 256, 178, 286}, {182, 256, 253, 286}, {257, 256, 328, 286},
    {20, 456, 176, 492}, {184, 456, 340, 492}, {196, 498, 340, 522}, {20, 526, 340, 548},
    {268, 312, 328, 330}};
static const int kSliderL = 44, kSliderR = 316, kSliderY = 234;
static const int kMinSize = 24;

enum Status { S_READY, S_RUN, S_STOP, S_ESTOP, S_ERR, S_SELECT };
enum { WM_STOPPED = WM_APP + 1 };
enum { HK_TOGGLE = 1, HK_ESTOP = 2, HK_SLOWER = 3, HK_FASTER = 4, HK_MODE = 5, TIMER_STATS = 1 };

// ---- Zustand --------------------------------------------------------------
static HINSTANCE g_inst;
static HWND g_main, g_frame, g_sel;
static HFONT g_fTitle, g_fBody, g_fSmall, g_fValue;
static RECT g_region;                       // Bildschirmkoordinaten (physische Pixel)
static bool g_hasRegion, g_running, g_selecting, g_topmost;
static int g_hover = B_NONE, g_drag = B_NONE;
static Status g_status = S_READY;
static WCHAR g_msg[96] = L"";
static volatile LONG g_fingers = 1, g_rate = 10, g_stopFlag;
static volatile LONG64 g_clicks;
static HANDLE g_thread, g_stopEvt;
static HWND g_target;
static RECT g_targetRect;
static POINT g_savedCursor;
static LONG64 g_lastClicks, g_lastQpc, g_measuredX10;   // gemessene Rate in Zehntel/s
static LONG64 g_qpf;

// Geschwindigkeitsprofile und Browser-Testmodus. Empfohlen/Maximum sind nur im Browser-Testmodus
// waehlbar; dieser erlaubt nur die lokale Testseite (Fenstertitel).
enum { P_MAN, P_RND, P_REC, P_MAX };
static volatile LONG g_profile;
// Zufall: Bereich (setzt die Oberflaeche), aktuelles Tempo (wuerfelt der Worker).
static volatile LONG g_rndLo = 5, g_rndHi = 12, g_rndNow, g_rndDirty;
static int g_handle;                                    // gezogener Griff: 0 = Min, 1 = Max
// Klickpause: nach g_pauseAfter Klicks g_pauseSec Sekunden warten. g_pauseLeft = Restsekunden (0 = keine Pause).
static bool g_pauseOn;
static volatile LONG g_pauseAfter = 100, g_pauseSec = 5, g_pauseEvery, g_pauseLeft;
static HWND g_edAfter, g_edSec;
static bool g_browser, g_browserRun;
static const WCHAR kTestTitle[] = L"TapLite Testseite";
static const int kRecTotal[4] = {100, 100, 100, 100};   // Empfohlen: Klicks/s gesamt je Finger-Modus (Benchmark)
#ifdef TL_BENCH
static volatile LONG g_benchTotal = -1;                 // nur Benchmark-Build: feste Gesamtrate, 0 = ungedrosselt
#endif
// Gesamtrate in Klicks/s; 0 = ungedrosselt (Maximum)
static LONG64 TotalRate() {
#ifdef TL_BENCH
    if (g_benchTotal >= 0) return g_benchTotal;
#endif
    if (g_profile == P_MAX) return 0;
    if (g_profile == P_REC) return kRecTotal[g_fingers - 1];
    if (g_profile == P_RND) return (LONG64)g_fingers * (g_rndNow ? g_rndNow : g_rndLo);   // nie 0 = ungedrosselt
    return (LONG64)g_fingers * g_rate;
}

static void SetStatus(Status s, const WCHAR* msg = L"") {
    g_status = s;
    lstrcpynW(g_msg, msg, 96);
    if (g_main) InvalidateRect(g_main, nullptr, FALSE);
}
static LONG64 Qpc() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

// ---- Zielpruefung / Klick-Worker -----------------------------------------
static bool IsShellWindow(HWND w) {
    WCHAR c[32];
    GetClassNameW(w, c, 32);
    return !lstrcmpW(c, L"Progman") || !lstrcmpW(c, L"WorkerW") || !lstrcmpW(c, L"Shell_TrayWnd") ||
           !lstrcmpW(c, L"Shell_SecondaryTrayWnd");
}

// 0 = ok, sonst Stopp-Grund (1 Ziel weg, 2 Ziel veraendert, 3 Ziel verdeckt, 4 Maus bewegt)
static int CheckTarget(const POINT& last, bool haveLast) {
    if (!IsWindow(g_target) || !IsWindowVisible(g_target) || IsIconic(g_target)) return 1;
    RECT rc;
    if (!GetWindowRect(g_target, &rc) || !EqualRect(&rc, &g_targetRect)) return 2;
    POINT cur;
    if (haveLast && GetCursorPos(&cur) && (abs(cur.x - last.x) > 4 || abs(cur.y - last.y) > 4)) return 4;
    return 0;
}

// Wartet die Pause ab; endet sofort bei Stopp. Rueckgabe wie CheckTarget.
static int Pause(const POINT& last, bool haveLast, LONG seconds) {
    LONG64 end = Qpc() + (LONG64)seconds * g_qpf, rest;
    int reason = 0;
    while (!reason && !g_stopFlag && (rest = end - Qpc()) > 0) {
        LONG left = (LONG)((rest + g_qpf - 1) / g_qpf);
        if (left != g_pauseLeft) { g_pauseLeft = left; InvalidateRect(g_main, nullptr, FALSE); }
        DWORD ms = (DWORD)(rest * 1000 / g_qpf) + 1;
        if (WaitForSingleObject(g_stopEvt, ms < 50 ? ms : 50) == WAIT_OBJECT_0) break;
        reason = CheckTarget(last, haveLast);
    }
    g_pauseLeft = 0;
    InvalidateRect(g_main, nullptr, FALSE);
    return reason;
}

static int ClickOnce(POINT& last, bool& haveLast, unsigned& rng) {
    if (int reason = CheckTarget(last, haveLast)) return reason;
    if (g_browserRun && (g_clicks & 7) == 0) {   // Browser-Testmodus: Seitentitel muss die lokale Testseite bleiben
        WCHAR t[64] = L"";
        GetWindowTextW(g_target, t, 64);
        if (wcsncmp(t, kTestTitle, ARRAYSIZE(kTestTitle) - 1) != 0) return 5;
    }
    NextRandom(rng);
    int w = g_region.right - g_region.left, h = g_region.bottom - g_region.top;
    POINT p = {g_region.left + (int)(rng % (unsigned)w), g_region.top + (int)((rng >> 11) % (unsigned)h)};
    HWND hit = WindowFromPoint(p);
    if (!hit || GetAncestor(hit, GA_ROOT) != g_target) return 3;
    if (g_stopFlag) return 0;
    SetCursorPos(p.x, p.y);
    INPUT in[2] = {};
    in[0].type = in[1].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, in, sizeof(INPUT));
    InterlockedIncrement64(&g_clicks);
    last = p; haveLast = true;
    return 0;
}

static DWORD WINAPI Worker(LPVOID) {
    HANDLE tm = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!tm) tm = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    HANDLE h[2] = {g_stopEvt, tm};
    LONG64 next = Qpc();
    POINT last = {};
    bool haveLast = false;
    unsigned rng = (unsigned)next | 1u;
    int reason = 0;
    TempoRoller roller;
    while (!g_stopFlag) {
        if (g_profile == P_RND) {
            bool force = InterlockedExchange(&g_rndDirty, 0) != 0;
            g_rndNow = roller.Update(Qpc(), g_qpf, {g_rndLo, g_rndHi}, force, rng);
        }
        LONG64 total = TotalRate();                              // alle Folgen gleichmaessig verschachtelt
        LONG64 period = total > 0 ? g_qpf / total : 0;
        next += period;
        LONG64 wait = total > 0 ? next - Qpc() : 0;
        if (wait > 0) {
            LARGE_INTEGER due;
            due.QuadPart = -(wait * 10000000LL / g_qpf);
            SetWaitableTimer(tm, &due, 0, nullptr, nullptr, FALSE);
            if (WaitForMultipleObjects(2, h, FALSE, INFINITE) == WAIT_OBJECT_0) break;
        } else if (-wait > period * 5) {
            next = Qpc();   // Rueckstand verwerfen statt Klick-Burst
        }
        if (g_stopFlag) break;
        LONG64 before = g_clicks;
        reason = ClickOnce(last, haveLast, rng);
        if (reason) break;
        if (g_pauseEvery && g_clicks != before && g_clicks % g_pauseEvery == 0) {
            reason = Pause(last, haveLast, g_pauseSec);
            if (reason) break;
            next = Qpc();   // nach der Pause normal weiter, kein Nachholen
        }
    }
    CloseHandle(tm);
    if (reason) PostMessageW(g_main, WM_STOPPED, reason, 0);
    return 0;
}

static void UpdateTitle() {
    WCHAR t[160];
    if (g_msg[0]) wsprintfW(t, L"TapLite · %I64d Klicks gesendet · %s", (LONG64)g_clicks, g_msg);
    else wsprintfW(t, L"TapLite · %I64d Klicks gesendet", (LONG64)g_clicks);
    SetWindowTextW(g_main, t);
}

static LONG ReadField(HWND e, LONG old, LONG max) {
    WCHAR t[12] = L"";
    GetWindowTextW(e, t, 12);
    LONG v = _wtol(t);
    v = v < 1 ? old : (v > max ? max : v);
    wsprintfW(t, L"%d", (int)v);
    SetWindowTextW(e, t);
    return v;
}
static void ReadPauseFields() {
    g_pauseAfter = ReadField(g_edAfter, g_pauseAfter, 100000);
    g_pauseSec = ReadField(g_edSec, g_pauseSec, 3600);
}
static void EnableFields() {
    EnableWindow(g_edAfter, g_pauseOn && !g_running);
    EnableWindow(g_edSec, g_pauseOn && !g_running);
}

static void StopRun(Status s, const WCHAR* msg) {
    if (!g_running) return;
    g_stopFlag = 1;
    SetEvent(g_stopEvt);
    WaitForSingleObject(g_thread, 3000);
    CloseHandle(g_thread); CloseHandle(g_stopEvt);
    g_thread = g_stopEvt = nullptr;
    g_running = false;
    g_pauseLeft = 0;
    EnableFields();
    UnregisterHotKey(g_main, HK_SLOWER); UnregisterHotKey(g_main, HK_FASTER); UnregisterHotKey(g_main, HK_MODE);
    KillTimer(g_main, TIMER_STATS);
    SetCursorPos(g_savedCursor.x, g_savedCursor.y);
    g_measuredX10 = 0;
    SetStatus(s, msg);
    UpdateTitle();
}

static bool PointInTarget(HWND t, int x, int y) {
    POINT p = {x, y};
    HWND hit = WindowFromPoint(p);
    return hit && GetAncestor(hit, GA_ROOT) == t;
}

static void StartRun() {
    if (g_running || g_selecting) return;
    if (!g_hasRegion) { SetStatus(S_ERR, L"Bitte zuerst einen Testbereich wählen."); return; }
    const RECT& r = g_region;
    HWND t = GetAncestor(WindowFromPoint({(r.left + r.right) / 2, (r.top + r.bottom) / 2}), GA_ROOT);
    DWORD pid = 0;
    if (t) GetWindowThreadProcessId(t, &pid);
    RECT wr;
    if (!t || pid == GetCurrentProcessId() || IsShellWindow(t) || !GetWindowRect(t, &wr)) {
        SetStatus(S_ERR, L"Kein gültiges Zielfenster im Bereich.");
        return;
    }
    if (r.left < wr.left || r.top < wr.top || r.right > wr.right || r.bottom > wr.bottom ||
        !PointInTarget(t, r.left, r.top) || !PointInTarget(t, r.right - 1, r.top) ||
        !PointInTarget(t, r.left, r.bottom - 1) || !PointInTarget(t, r.right - 1, r.bottom - 1)) {
        SetStatus(S_ERR, L"Bereich liegt nicht vollständig in einem Fenster.");
        return;
    }
    if (g_browser) {
        WCHAR title[64] = L"";
        GetWindowTextW(t, title, 64);
        if (wcsncmp(title, kTestTitle, ARRAYSIZE(kTestTitle) - 1) != 0) {
            SetStatus(S_ERR, L"Browser-Testmodus: Ziel ist nicht die lokale Testseite.");
            return;
        }
    }
    g_browserRun = g_browser;
    g_target = t; g_targetRect = wr;
    GetCursorPos(&g_savedCursor);
    g_stopFlag = 0; g_rndNow = 0; g_rndDirty = 1; g_clicks = 0; g_lastClicks = 0; g_lastQpc = Qpc(); g_measuredX10 = 0;
    ReadPauseFields();
    g_pauseEvery = g_pauseOn ? g_pauseAfter : 0;
    g_pauseLeft = 0;
    g_stopEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_thread = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
    if (!g_thread) { CloseHandle(g_stopEvt); SetStatus(S_ERR, L"Thread konnte nicht gestartet werden."); return; }
    g_running = true;
    EnableFields();
    RegisterHotKey(g_main, HK_SLOWER, MOD_NOREPEAT, VK_F5);   // Live-Steuerung nur waehrend des Betriebs
    RegisterHotKey(g_main, HK_FASTER, MOD_NOREPEAT, VK_F6);
    RegisterHotKey(g_main, HK_MODE, MOD_NOREPEAT, VK_F7);
    SetTimer(g_main, TIMER_STATS, 500, nullptr);
    SetStatus(S_RUN);
}

// ---- Rahmen-Overlay (klick-durchlaessig, ausserhalb des Bereichs) --------
static int FrameThick() { return (int)(2 * GetDpiForWindow(g_main) / 96); }

static void UpdateFrame() {
    if (!g_hasRegion || g_selecting) { ShowWindow(g_frame, SW_HIDE); return; }
    int t = FrameThick(), m = t + 1;
    SetWindowPos(g_frame, HWND_TOPMOST, g_region.left - m, g_region.top - m, g_region.right - g_region.left + 2 * m,
                 g_region.bottom - g_region.top + 2 * m, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_frame, nullptr, TRUE);
}

static LRESULT CALLBACK FrameProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT rc; GetClientRect(w, &rc);
        HBRUSH k = CreateSolidBrush(cKey), b = CreateSolidBrush(cMint);
        FillRect(dc, &rc, k);
        for (int i = FrameThick(); i > 0; --i) { FrameRect(dc, &rc, b); InflateRect(&rc, -1, -1); }
        DeleteObject(k); DeleteObject(b);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(w, m, wp, lp);
}

// ---- Bereichsauswahl-Overlay ---------------------------------------------
static void EndSelect(bool committed, const RECT* r) {
    if (committed) { g_region = *r; g_hasRegion = true; }
    g_selecting = false;
    DestroyWindow(g_sel);
    g_sel = nullptr;
    SetStatus(committed ? S_READY : (g_hasRegion ? S_STOP : S_READY),
              committed ? L"" : (g_hasRegion ? L"Auswahl abgebrochen." : L"Kein Testbereich gewählt."));
    UpdateFrame();
    if (g_main) { SetForegroundWindow(g_main); InvalidateRect(g_main, nullptr, FALSE); }
}

static LRESULT CALLBACK SelProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    static POINT a, b;
    static bool drag;
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    auto sel = [&]() {
        RECT r = {a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y, a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y};
        return r;
    };
    switch (m) {
    case WM_SETCURSOR: SetCursor(LoadCursorW(nullptr, IDC_CROSS)); return TRUE;
    case WM_LBUTTONDOWN:
        a = b = {(short)LOWORD(lp), (short)HIWORD(lp)};
        drag = true; SetCapture(w); InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE:
        if (drag) {
            RECT o = sel();
            b = {(short)LOWORD(lp), (short)HIWORD(lp)};
            RECT n = sel();
            UnionRect(&o, &o, &n);
            InflateRect(&o, 6, 6);
            InvalidateRect(w, &o, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (drag) {
            drag = false; ReleaseCapture();
            RECT r = sel();
            if (r.right - r.left >= kMinSize && r.bottom - r.top >= kMinSize) {
                OffsetRect(&r, vx, vy);
                EndSelect(true, &r);
            } else {
                InvalidateRect(w, nullptr, FALSE);
            }
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { drag = false; ReleaseCapture(); EndSelect(false, nullptr); }
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT s = sel();
        bool has = drag && s.right > s.left && s.bottom > s.top;
        int save = SaveDC(dc);
        if (has) ExcludeClipRect(dc, s.left, s.top, s.right, s.bottom);
        HBRUSH bg = CreateSolidBrush(cBg);
        FillRect(dc, &ps.rcPaint, bg);
        DeleteObject(bg);
        RestoreDC(dc, save);
        if (has) {
            HBRUSH f = CreateSolidBrush(CLR(0x1C, 0x4B, 0x4A)), e = CreateSolidBrush(cMint);
            RECT in = s;
            FillRect(dc, &in, f);
            FrameRect(dc, &s, e); InflateRect(&s, -1, -1); FrameRect(dc, &s, e);
            DeleteObject(f); DeleteObject(e);
        }
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi);
        RECT tr = {mi.rcMonitor.left - vx, mi.rcMonitor.top - vy, mi.rcMonitor.right - vx, mi.rcMonitor.bottom - vy};
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, cText);
        SelectObject(dc, g_fValue);
        DrawTextW(dc, L"Testbereich mit gedrückter Maustaste aufziehen   ·   Esc = Abbrechen", -1, &tr,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(w, &ps);
        return 0;
    }
    }
    return DefWindowProcW(w, m, wp, lp);
}

static void BeginSelect() {
    if (g_selecting) return;
    StopRun(S_STOP, L"Pausiert: Bereichsauswahl läuft.");
    g_selecting = true;
    UpdateFrame();
    SetStatus(S_SELECT);
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    g_sel = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW, L"TapLiteSel", L"", WS_POPUP, vx, vy,
                            GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN), nullptr,
                            nullptr, g_inst, nullptr);
    SetLayeredWindowAttributes(g_sel, 0, 150, LWA_ALPHA);
    ShowWindow(g_sel, SW_SHOW);
    SetForegroundWindow(g_sel);
    SetFocus(g_sel);
}

// ---- Zeichnen -------------------------------------------------------------
static int g_dpi = 96;
static int Sc(int v) { return MulDiv(v, g_dpi, 96); }
static RECT BtnRect(int i) { return {Sc(kBtn[i][0]), Sc(kBtn[i][1]), Sc(kBtn[i][2]), Sc(kBtn[i][3])}; }
static RECT LRect(int l, int t, int r, int b) { return {Sc(l), Sc(t), Sc(r), Sc(b)}; }

static void MakeFonts() {
    g_dpi = GetDpiForWindow(g_main);
    HFONT* fs[4] = {&g_fTitle, &g_fBody, &g_fSmall, &g_fValue};
    for (HFONT* f : fs) if (*f) DeleteObject(*f);
    auto mk = [](int px, int weight) {
        return CreateFontW(-Sc(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    };
    g_fTitle = mk(22, FW_BOLD); g_fBody = mk(13, FW_NORMAL); g_fSmall = mk(10, FW_SEMIBOLD); g_fValue = mk(15, FW_SEMIBOLD);
}

static void Round(HDC dc, RECT r, int rad, COLORREF fill, COLORREF line) {
    HPEN p = CreatePen(PS_SOLID, 1, line);
    HBRUSH b = CreateSolidBrush(fill);
    HGDIOBJ op = SelectObject(dc, p), ob = SelectObject(dc, b);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, Sc(rad) * 2, Sc(rad) * 2);
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(p); DeleteObject(b);
}
static void Txt(HDC dc, HFONT f, COLORREF c, RECT r, UINT fl, const WCHAR* s) {
    SelectObject(dc, f); SetTextColor(dc, c);
    DrawTextW(dc, s, -1, &r, fl | DT_SINGLELINE | DT_NOPREFIX);
}
static void Dot(HDC dc, int cx, int cy, int rad, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c); HPEN p = CreatePen(PS_SOLID, 1, c);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    Ellipse(dc, cx - rad, cy - rad, cx + rad, cy + rad);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
}

static bool Enabled(int id) {
    switch (id) {
    case B_START: return g_hasRegion && !g_running && !g_selecting;
    case B_STOP: return g_running;
    case B_RESEL: return !g_selecting;
    case B_PAUSE: return !g_running;
    case B_P2: case B_P3: return g_browser;
    }
    return true;
}

static void Button(HDC dc, int id, COLORREF fill, COLORREF line, COLORREF tc, const WCHAR* label) {
    bool en = Enabled(id), hov = en && g_hover == id;
    RECT r = BtnRect(id);
    if (!en) { fill = cBg2; line = cLine; tc = CLR(0x4A, 0x5A, 0x6E); }
    else if (hov) { line = cMint; }
    Round(dc, r, 8, fill, line);
    Txt(dc, g_fValue, tc, r, DT_CENTER | DT_VCENTER, label);
}

static void DrawSwitch(HDC dc, int id, bool on, const WCHAR* label) {
    RECT t = BtnRect(id);
    int sw = Sc(30), sh = Sc(16), sx = t.right - sw, sy = (t.top + t.bottom - sh) / 2;
    RECT sr = {sx, sy, sx + sw, sy + sh};
    Round(dc, sr, 8, on ? cMint2 : cBg2, on ? cMint2 : cLine);
    Dot(dc, on ? sx + sw - Sc(8) : sx + Sc(8), sy + sh / 2, Sc(5), on ? cBg : cMute);
    RECT lr = {t.left, t.top, sx - Sc(8), t.bottom};
    Txt(dc, g_fSmall, cMute, lr, DT_RIGHT | DT_VCENTER, label);
}

static int RateX(int rate) { return Sc(kSliderL) + (Sc(kSliderR) - Sc(kSliderL)) * (rate - 1) / 29; }

static void Paint(HDC dc) {
    RECT c; GetClientRect(g_main, &c);
    HBRUSH bg = CreateSolidBrush(cBg);
    FillRect(dc, &c, bg); DeleteObject(bg);
    SetBkMode(dc, TRANSPARENT);
    WCHAR b[128];

    // Kopf
    Txt(dc, g_fTitle, cText, LRect(20, 10, 200, 38), DT_LEFT | DT_VCENTER, L"TapLite");
    Txt(dc, g_fSmall, cMute, LRect(21, 36, 220, 52), DT_LEFT | DT_VCENTER, L"AUTORISIERTE LOKALE UI-TESTS");
    static const WCHAR* const names[] = {L"Bereit", L"Läuft", L"Gestoppt", L"Not-Aus", L"Fehler", L"Auswahl"};
    COLORREF sc[] = {cMute, cOk, cMute, cErr, cErr, cMint};
    bool pausing = g_running && g_pauseLeft > 0;
    Round(dc, LRect(240, 16, 340, 42), 13, cBg2, cLine);
    Dot(dc, Sc(256), Sc(29), Sc(4), pausing ? cMint : sc[g_status]);
    Txt(dc, g_fBody, cText, LRect(266, 16, 336, 42), DT_LEFT | DT_VCENTER, pausing ? L"Pause" : names[g_status]);

    // Bereich
    Round(dc, LRect(20, 58, 340, 118), 10, cCard, cLine);
    Txt(dc, g_fSmall, cMute, LRect(32, 66, 230, 82), DT_LEFT | DT_VCENTER, L"TESTBEREICH");
    if (g_hasRegion) {
        wsprintfW(b, L"%d × %d px  ·  (%d, %d)", g_region.right - g_region.left, g_region.bottom - g_region.top,
                  g_region.left, g_region.top);
        Txt(dc, g_fBody, cText, LRect(32, 84, 232, 106), DT_LEFT | DT_VCENTER, b);
    } else {
        Txt(dc, g_fBody, cMute, LRect(32, 84, 232, 106), DT_LEFT | DT_VCENTER, L"Nicht festgelegt");
    }
    Button(dc, B_RESEL, cBg2, cLine, cMint, L"Neu wählen");

    // Finger-Modus
    Round(dc, LRect(20, 126, 340, 186), 10, cCard, cLine);
    Txt(dc, g_fSmall, cMute, LRect(32, 132, 328, 148), DT_LEFT | DT_VCENTER, L"FINGER-MODUS  ·  LOGISCHE KLICKFOLGEN");
    for (int i = 0; i < 4; ++i) {
        bool on = g_fingers == i + 1;
        wsprintfW(b, i ? L"%d Finger" : L"%d Finger", i + 1);
        RECT r = BtnRect(B_F1 + i);
        Round(dc, r, 7, on ? cMint : cBg2, on ? cMint : (g_hover == B_F1 + i ? cMint2 : cLine));
        Txt(dc, g_fBody, on ? cBg : cText, r, DT_CENTER | DT_VCENTER, b);
    }

    // Geschwindigkeit
    Round(dc, LRect(20, 194, 340, 300), 10, cCard, cLine);
    Txt(dc, g_fSmall, cMute, LRect(32, 200, 250, 216), DT_LEFT | DT_VCENTER, L"KLICKS PRO SEKUNDE  ·  JE FOLGE");
    if (g_profile == P_REC) lstrcpyW(b, L"Empfohlen");
    else if (g_profile == P_MAX) lstrcpyW(b, L"Maximum");
    else if (g_profile == P_RND) wsprintfW(b, L"%d–%d / s", (int)g_rndLo, (int)g_rndHi);
    else wsprintfW(b, L"%d / s", (int)g_rate);
    Txt(dc, g_fValue, cMint, LRect(240, 198, 328, 218), DT_RIGHT | DT_VCENTER, b);
    int x0 = Sc(kSliderL), x1 = Sc(kSliderR), y = Sc(kSliderY);
    bool rnd = g_profile == P_RND, off = g_profile >= P_REC;
    int tx = RateX(rnd ? g_rndHi : g_rate), from = rnd ? RateX(g_rndLo) : x0;
    HPEN tp = CreatePen(PS_SOLID, Sc(4), cLine), fp = CreatePen(PS_SOLID, Sc(4), off ? cMute : cMint2);
    HGDIOBJ op = SelectObject(dc, tp);
    MoveToEx(dc, x0, y, nullptr); LineTo(dc, x1, y);
    SelectObject(dc, fp);
    MoveToEx(dc, from, y, nullptr); LineTo(dc, tx, y);
    SelectObject(dc, op); DeleteObject(tp); DeleteObject(fp);
    bool drag = g_drag == B_SLIDER;
    if (rnd) Dot(dc, from, y, Sc(drag && g_handle == 0 ? 9 : 8), cMint);
    Dot(dc, tx, y, Sc(drag && (!rnd || g_handle == 1) ? 9 : 8), off ? cMute : cMint);
    static const WCHAR* const prof[4] = {L"Manuell", L"Zufall", L"Empfohlen", L"Maximum"};
    for (int i = 0; i < 4; ++i) {
        bool on = g_profile == i, en = Enabled(B_P0 + i);
        RECT r = BtnRect(B_P0 + i);
        Round(dc, r, 7, on ? cMint : cBg2, on ? cMint : (en && g_hover == B_P0 + i ? cMint2 : cLine));
        Txt(dc, g_fBody, on ? cBg : (en ? cText : CLR(0x4A, 0x5A, 0x6E)), r, DT_CENTER | DT_VCENTER, prof[i]);
    }

    // Pause
    Round(dc, LRect(20, 308, 340, 368), 10, cCard, cLine);
    Txt(dc, g_fSmall, cMute, LRect(32, 313, 200, 329), DT_LEFT | DT_VCENTER, L"KLICKPAUSE");
    DrawSwitch(dc, B_PAUSE, g_pauseOn, g_pauseOn ? L"AN" : L"AUS");
    Round(dc, LRect(66, 336, 136, 360), 6, cBg2, cLine);
    Round(dc, LRect(208, 336, 266, 360), 6, cBg2, cLine);
    COLORREF pc = g_pauseOn ? cText : cMute;
    Txt(dc, g_fBody, pc, LRect(32, 336, 64, 360), DT_LEFT | DT_VCENTER, L"nach");
    Txt(dc, g_fBody, pc, LRect(142, 336, 182, 360), DT_LEFT | DT_VCENTER, L"Klicks");
    Txt(dc, g_fBody, pc, LRect(184, 336, 206, 360), DT_LEFT | DT_VCENTER, L"für");
    Txt(dc, g_fBody, pc, LRect(272, 336, 332, 360), DT_LEFT | DT_VCENTER, L"Sek.");

    // Kennzahlen
    Round(dc, LRect(20, 376, 340, 428), 10, cCard, cLine);
    static const WCHAR* const cap[] = {L"THEORETISCH", L"GEMESSEN", L"KLICKS"};
    WCHAR v[3][32];
    if (g_profile == P_MAX) lstrcpyW(v[0], L"max.");
    else if (g_profile == P_RND && !(g_running && g_rndNow))     // steht: Gesamtbereich zeigen
        wsprintfW(v[0], L"%d–%d / s", (int)(g_fingers * g_rndLo), (int)(g_fingers * g_rndHi));
    else wsprintfW(v[0], L"%d / s", (int)TotalRate());
    if (g_running) wsprintfW(v[1], L"%d,%d / s", (int)(g_measuredX10 / 10), (int)(g_measuredX10 % 10));
    else lstrcpyW(v[1], L"—");
    wsprintfW(v[2], L"%I64d", (LONG64)g_clicks);
    for (int i = 0; i < 3; ++i) {
        int l = 32 + i * 100;
        Txt(dc, g_fSmall, cMute, LRect(l, 382, l + 96, 398), DT_LEFT | DT_VCENTER, cap[i]);
        Txt(dc, g_fValue, i == 1 && g_running ? cMint : cText, LRect(l, 400, l + 96, 422), DT_LEFT | DT_VCENTER, v[i]);
    }

    // Meldung
    if (pausing) wsprintfW(b, L"Pause – weiter in %d s", (int)g_pauseLeft);
    Txt(dc, g_fSmall, g_status == S_ERR || g_status == S_ESTOP ? cErr : cMute, LRect(20, 434, 340, 452),
        DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS,
        pausing ? b : g_status == S_RUN && !g_msg[0] ? L"Live: F5/F6 Tempo/Profil  ·  F7 Modus  ·  Maus = Stopp" : g_msg);

    // Steuerung
    Button(dc, B_START, cMint, cMint, cBg, L"START");
    Button(dc, B_STOP, CLR(0x3A, 0x16, 0x1C), cErr, CLR(0xFC, 0xA5, 0xA5), L"STOPP");

    // Fuss
    Txt(dc, g_fSmall, cMute, LRect(20, 498, 190, 522), DT_LEFT | DT_VCENTER, L"F8 START/STOPP  ·  F9 NOT-AUS");
    DrawSwitch(dc, B_TOP, g_topmost, L"IMMER OBEN");
    DrawSwitch(dc, B_BROWSER, g_browser, L"BROWSER-TESTMODUS (NUR LOKALE TESTSEITE)");
}

static int HitTest(int x, int y) {
    POINT p = {x, y};
    for (int i = 0; i < B_COUNT; ++i) {
        RECT r = BtnRect(i);
        if (PtInRect(&r, p)) return i;
    }
    return B_NONE;
}

static void Redraw() { InvalidateRect(g_main, nullptr, FALSE); }

static void SetRange(TempoRange r) {
    if (r.lo == g_rndLo && r.hi == g_rndHi) return;   // sonst wuerfelt jede Mausbewegung neu
    g_rndLo = r.lo; g_rndHi = r.hi;
    g_rndDirty = 1;
    Redraw();
}

static int TempoFromX(int x) {
    int x0 = Sc(kSliderL), x1 = Sc(kSliderR);
    return ClampTempo(1 + ((x - x0) * 29 + (x1 - x0) / 2) / (x1 - x0));
}

// Beim Anfassen den naeheren Griff waehlen; liegen beide aufeinander, entscheidet die Seite.
static void PickHandle(int x) {
    int a = RateX(g_rndLo), b = RateX(g_rndHi);
    if (a == b) g_handle = x > a || (x == a && g_rndHi < kTempoMax);
    else g_handle = abs(x - b) < abs(x - a);
}

static void SetRateFromX(int x) {
    int v = TempoFromX(x);
    if (g_profile == P_RND) {
        TempoRange r{g_rndLo, g_rndHi};
        if (g_handle) SetHi(r, v); else SetLo(r, v);
        SetRange(r);
        return;
    }
    g_rate = v;
    g_profile = P_MAN;
    Redraw();
}

// F5/F6 und Pfeiltasten im Zufallsmodus: ganzen Bereich verschieben.
static void ShiftRange(int d) {
    TempoRange r{g_rndLo, g_rndHi};
    Shift(r, d);
    SetRange(r);
}

// F5 (d = -1) / F6 (d = +1)
static void StepSpeed(int d) {
    if (g_profile == P_RND) { ShiftRange(d); return; }
    if (d < 0) {
        if (g_profile == P_MAX) g_profile = P_REC;
        else if (g_profile == P_REC) { g_profile = P_MAN; g_rate = 30; }
        else if (g_rate > 1) --g_rate;
    } else {
        if (g_profile == P_MAN && g_rate < 30) ++g_rate;
        else if (g_browser && g_profile == P_MAN) g_profile = P_REC;
        else if (g_browser && g_profile == P_REC) g_profile = P_MAX;
    }
    Redraw();
}

static void Toggle() { if (g_running) StopRun(S_STOP, L""); else StartRun(); }

static void Activate(int id) {
    switch (id) {
    case B_RESEL: BeginSelect(); break;
    case B_F1: case B_F2: case B_F3: case B_F4: g_fingers = id - B_F1 + 1; InvalidateRect(g_main, nullptr, FALSE); break;
    case B_P0: case B_P1: case B_P2: case B_P3: g_rndDirty = 1; g_profile = id - B_P0; Redraw(); break;
    case B_BROWSER:
        g_browser = !g_browser;
        if (!g_browser && g_profile >= P_REC) g_profile = P_MAN;   // nur im Browser-Testmodus
        InvalidateRect(g_main, nullptr, FALSE);
        break;
    case B_PAUSE:
        if (g_running) break;
        g_pauseOn = !g_pauseOn; EnableFields(); Redraw(); break;
    case B_START: StartRun(); break;
    case B_STOP: StopRun(S_STOP, L""); break;
    case B_TOP:
        g_topmost = !g_topmost;
        SetWindowPos(g_main, g_topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        InvalidateRect(g_main, nullptr, FALSE);
        break;
    }
}

// ---- Hauptfenster ---------------------------------------------------------
static void LayoutFields() {
    SetWindowPos(g_edAfter, nullptr, Sc(72), Sc(339), Sc(58), Sc(19), SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(g_edSec, nullptr, Sc(214), Sc(339), Sc(46), Sc(19), SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(g_edAfter, WM_SETFONT, (WPARAM)g_fValue, TRUE);
    SendMessageW(g_edSec, WM_SETFONT, (WPARAM)g_fValue, TRUE);
}
static HWND MakeField(HWND parent, LONG value, int digits) {
    WCHAR t[12];
    wsprintfW(t, L"%d", (int)value);
    HWND e = CreateWindowExW(0, L"EDIT", t, WS_CHILD | WS_VISIBLE | WS_DISABLED | ES_NUMBER | ES_CENTER, 0, 0, 10, 10,
                             parent, nullptr, g_inst, nullptr);
    SendMessageW(e, EM_SETLIMITTEXT, digits, 0);
    return e;
}

static LRESULT CALLBACK MainProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        g_main = w;
        BOOL dark = TRUE;
        DwmSetWindowAttribute(w, 20, &dark, sizeof(dark));                 // DWMWA_USE_IMMERSIVE_DARK_MODE
        COLORREF cap = cBg, brd = cLine, txt = cText;
        DwmSetWindowAttribute(w, 35, &cap, sizeof(cap));                   // Titelleistenfarbe (Win11)
        DwmSetWindowAttribute(w, 34, &brd, sizeof(brd));
        DwmSetWindowAttribute(w, 36, &txt, sizeof(txt));
        MakeFonts();
        bool k8 = RegisterHotKey(w, HK_TOGGLE, MOD_NOREPEAT, VK_F8), k9 = RegisterHotKey(w, HK_ESTOP, MOD_NOREPEAT, VK_F9);
        if (!k8 || !k9) SetStatus(S_ERR, L"Hotkey F8/F9 bereits belegt!");
        g_frame = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                  L"TapLiteFrame", L"", WS_POPUP, 0, 0, 10, 10, w, nullptr, g_inst, nullptr);
        SetLayeredWindowAttributes(g_frame, cKey, 0, LWA_COLORKEY);
        g_edAfter = MakeField(w, g_pauseAfter, 6);
        g_edSec = MakeField(w, g_pauseSec, 4);
        LayoutFields();
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT c; GetClientRect(w, &c);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, c.right, c.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        Paint(mem);
        BitBlt(dc, 0, 0, c.right, c.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {                              // Felder dunkel (gesperrt = STATIC)
        static HBRUSH field;
        if (!field) field = CreateSolidBrush(cBg2);
        SetTextColor((HDC)wp, m == WM_CTLCOLOREDIT ? cText : cMute);
        SetBkColor((HDC)wp, cBg2);
        return (LRESULT)field;
    }
    case WM_COMMAND:
        if (lp && HIWORD(wp) == EN_KILLFOCUS) ReadPauseFields();
        return 0;
    case WM_MOUSEMOVE: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        if (g_drag == B_SLIDER) { SetRateFromX(x); return 0; }
        int h = HitTest(x, y);
        if (h != g_hover) {
            g_hover = h; InvalidateRect(w, nullptr, FALSE);
            TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
        }
        return 0;
    }
    case WM_MOUSELEAVE: g_hover = B_NONE; InvalidateRect(w, nullptr, FALSE); return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && g_hover != B_NONE && Enabled(g_hover)) { SetCursor(LoadCursorW(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_LBUTTONDOWN: {
        SetFocus(w);   // Zahlenfeld verlassen
        int h = HitTest((short)LOWORD(lp), (short)HIWORD(lp));
        if (h == B_SLIDER) { g_drag = B_SLIDER; SetCapture(w); PickHandle((short)LOWORD(lp)); SetRateFromX((short)LOWORD(lp)); }
        else g_drag = h;
        return 0;
    }
    case WM_LBUTTONUP: {
        int was = g_drag;
        g_drag = B_NONE;
        if (GetCapture() == w) ReleaseCapture();
        if (was != B_NONE && was != B_SLIDER && HitTest((short)LOWORD(lp), (short)HIWORD(lp)) == was && Enabled(was)) Activate(was);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp >= '1' && wp <= '4') { g_fingers = (LONG)(wp - '0'); InvalidateRect(w, nullptr, FALSE); }
        else if (wp == VK_LEFT || wp == VK_DOWN) { if (g_profile == P_RND) ShiftRange(-1); else if (g_rate > 1) --g_rate; Redraw(); }
        else if (wp == VK_RIGHT || wp == VK_UP) { if (g_profile == P_RND) ShiftRange(1); else if (g_rate < 30) ++g_rate; Redraw(); }
        return 0;
    case WM_HOTKEY:
        if (wp == HK_TOGGLE) Toggle();
        else if (wp == HK_SLOWER) StepSpeed(-1);
        else if (wp == HK_FASTER) StepSpeed(1);
        else if (wp == HK_MODE) { g_fingers = g_fingers % 4 + 1; InvalidateRect(w, nullptr, FALSE); }
        else if (wp == HK_ESTOP) {
            g_stopFlag = 1;                                  // sofort, noch vor dem Join
            if (g_selecting) EndSelect(false, nullptr);
            if (g_running) StopRun(S_ESTOP, L"NOT-AUS ausgelöst (F9).");
            else SetStatus(S_ESTOP, L"NOT-AUS ausgelöst (F9).");
        }
        return 0;
    case WM_STOPPED: {
        static const WCHAR* const why[] = {L"", L"Zielfenster verloren oder minimiert.", L"Zielfenster verändert (Position/Größe).",
                                           L"Zielfläche verdeckt – Klick außerhalb des Ziels verhindert.", L"Manuelle Mausbewegung erkannt.", L"Seitentitel ist nicht mehr die lokale Testseite."};
        StopRun(wp == 4 ? S_STOP : S_ERR, why[wp < 6 ? wp : 0]);
        return 0;
    }
    case WM_TIMER:
        if (wp == TIMER_STATS && g_running) {
            LONG64 now = Qpc(), n = g_clicks;
            if (now > g_lastQpc) g_measuredX10 = (n - g_lastClicks) * 10 * g_qpf / (now - g_lastQpc);
            g_lastClicks = n; g_lastQpc = now;
            UpdateTitle();
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    case WM_DISPLAYCHANGE:
        StopRun(S_ERR, L"Anzeigekonfiguration geändert – Bereich neu wählen.");
        if (g_hasRegion) { g_hasRegion = false; UpdateFrame(); SetStatus(S_ERR, L"Anzeigekonfiguration geändert – Bereich neu wählen."); }
        return 0;
    case WM_DPICHANGED: {
        RECT* r = (RECT*)lp;
        SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        MakeFonts();
        LayoutFields();
        UpdateFrame();
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    }
    case WM_CLOSE: DestroyWindow(w); return 0;
    case WM_DESTROY:
        g_stopFlag = 1;
        StopRun(S_STOP, L"");
        UnregisterHotKey(w, HK_TOGGLE); UnregisterHotKey(w, HK_ESTOP);
        if (g_sel) DestroyWindow(g_sel);
        DestroyWindow(g_frame);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    g_inst = inst;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); g_qpf = f.QuadPart;
    WNDCLASSW wc = {};
    wc.hInstance = inst; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpfnWndProc = FrameProc; wc.lpszClassName = L"TapLiteFrame"; RegisterClassW(&wc);
    wc.lpfnWndProc = SelProc; wc.lpszClassName = L"TapLiteSel"; RegisterClassW(&wc);
    wc.lpfnWndProc = MainProc; wc.lpszClassName = L"TapLiteMain"; RegisterClassW(&wc);

    // Client 360x484 (logisch) auf Monitor-DPI skaliert, mittig auf dem Primaermonitor
    POINT zero = {0, 0};
    HMONITOR mon = MonitorFromPoint(zero, MONITOR_DEFAULTTOPRIMARY);
    UINT dx = 96, dy = 96;
    {
        typedef HRESULT(WINAPI * Fn)(HMONITOR, int, UINT*, UINT*);
        HMODULE sh = LoadLibraryW(L"shcore.dll");
        Fn fn = sh ? (Fn)GetProcAddress(sh, "GetDpiForMonitor") : nullptr;
        if (fn) fn(mon, 0, &dx, &dy);
    }
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = {0, 0, MulDiv(360, dx, 96), MulDiv(552, dx, 96)};
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, dx);
    MONITORINFO mi = {};
        mi.cbSize = sizeof(mi); GetMonitorInfoW(mon, &mi);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    int x = (mi.rcWork.left + mi.rcWork.right - ww) / 2, y = (mi.rcWork.top + mi.rcWork.bottom - wh) / 2;
    HWND w = CreateWindowExW(0, L"TapLiteMain", L"TapLite", style, x, y, ww, wh, nullptr, nullptr, inst, nullptr);
    if (!w) return 1;
#ifdef TL_BENCH
    {
        const WCHAR* cl = GetCommandLineW();
        if (wcsstr(cl, L"--browser")) g_browser = true;
        if (const WCHAR* p = wcsstr(cl, L"--total=")) g_benchTotal = _wtol(p + 8);
    }
#endif
    ShowWindow(w, SW_SHOW);
    UpdateWindow(w);
    PostMessageW(w, WM_COMMAND, 0, 0);   // erster Start: Bereichsauswahl nach dem ersten Paint
    MSG msg;
    bool first = true;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (first && msg.message == WM_COMMAND && msg.hwnd == w) { first = false; BeginSelect(); continue; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
