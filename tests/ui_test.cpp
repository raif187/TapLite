// Bedienlogik von TapLite ohne sichtbares Fenster, ohne Maus und ohne Klicks.
// Aufruf: ui_test.exe [bild.bmp]  (rendert das Fenster mit aktivem Zufallsprofil)
#include <cstdio>
#include "../src/taplite.cpp"
static int fails;
#define CHECK(c) do { if (!(c)) { ++fails; printf("FEHLER Zeile %d: %s\n", __LINE__, #c); } } while (0)

static void SaveBmp(const char* path, int w, int h) {
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    BITMAPINFO bi = {};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    SelectObject(dc, bmp);
    SetWindowPos(g_main, nullptr, -4000, -4000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(g_main, SW_SHOWNOACTIVATE); UpdateWindow(g_main);
    PrintWindow(g_main, dc, PW_CLIENTONLY);
    GdiFlush();
    BITMAPFILEHEADER fh = {0x4D42, (DWORD)(54 + w * h * 4), 0, 0, 54};
    if (FILE* f = fopen(path, "wb")) {
        fwrite(&fh, sizeof(fh), 1, f); fwrite(&bi.bmiHeader, 40, 1, f); fwrite(bits, 4, (size_t)w * h, f); fclose(f);
    }
    DeleteDC(dc); DeleteObject(bmp); ReleaseDC(nullptr, screen);
}

int main(int argc, char** argv) {
    LARGE_INTEGER q; QueryPerformanceFrequency(&q); g_qpf = q.QuadPart;
    g_inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc = {};
    wc.hInstance = g_inst;
    wc.lpfnWndProc = FrameProc; wc.lpszClassName = L"TapLiteFrame"; RegisterClassW(&wc);
    wc.lpfnWndProc = MainProc; wc.lpszClassName = L"TapLiteMain"; RegisterClassW(&wc);
    CreateWindowExW(0, L"TapLiteMain", L"UiTest", WS_POPUP, 0, 0, 360, 552, nullptr, nullptr, g_inst, nullptr);
    CHECK(g_main != nullptr);

    Activate(B_P1); CHECK(g_profile == P_RND);                    // ohne Browser-Testmodus nutzbar
    CHECK(!Enabled(B_P2) && !Enabled(B_P3));
    PickHandle(RateX(5)); CHECK(g_handle == 0); SetRateFromX(RateX(3));  CHECK(g_rndLo == 3 && g_rndHi == 12);
    PickHandle(RateX(12)); CHECK(g_handle == 1); SetRateFromX(RateX(20)); CHECK(g_rndLo == 3 && g_rndHi == 20);
    CHECK(g_profile == P_RND);                                    // Regler wechselt nicht auf Manuell
    g_rndDirty = 0; SetRateFromX(RateX(20)); CHECK(!g_rndDirty);  // unveraendert: nicht neu wuerfeln
    SetRateFromX(RateX(21)); CHECK(g_rndDirty);
    SetRange({9, 9}); PickHandle(RateX(9) + 3); CHECK(g_handle == 1);
    PickHandle(RateX(9) - 3); CHECK(g_handle == 0);
    SetRange({5, 12});
    StepSpeed(1); CHECK(g_rndLo == 6 && g_rndHi == 13);
    StepSpeed(-1); CHECK(g_rndLo == 5 && g_rndHi == 12);
    MainProc(g_main, WM_KEYDOWN, VK_RIGHT, 0); CHECK(g_rndLo == 6 && g_rate == 10);

    // Worker ohne Zielfenster: wuerfelt, bricht dann vor jedem Klick ab.
    g_fingers = 2; g_rndNow = 0; g_rndDirty = 1; g_stopFlag = 0; g_target = nullptr;
    g_stopEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    Worker(nullptr);
    CHECK(g_rndNow >= 6 && g_rndNow <= 13 && TotalRate() == 2 * g_rndNow && g_clicks == 0);
    CloseHandle(g_stopEvt); g_stopEvt = nullptr; g_fingers = 1;

    Activate(B_BROWSER); Activate(B_P3); CHECK(g_profile == P_MAX);
    StepSpeed(-1); CHECK(g_profile == P_REC);
    StepSpeed(-1); CHECK(g_profile == P_MAN && g_rate == 30);
    StepSpeed(1); CHECK(g_profile == P_REC);
    Activate(B_BROWSER); CHECK(g_profile == P_MAN);
    Activate(B_P1); Activate(B_BROWSER); Activate(B_BROWSER); CHECK(g_profile == P_RND);

    // Klickpause: Schalter, Felder, Wartelogik (ohne Klicks)
    CHECK(!g_pauseOn && !IsWindowEnabled(g_edAfter));
    Activate(B_PAUSE); CHECK(g_pauseOn && IsWindowEnabled(g_edAfter) && IsWindowEnabled(g_edSec));
    SetWindowTextW(g_edAfter, L"250"); SetWindowTextW(g_edSec, L"9999"); ReadPauseFields();
    CHECK(g_pauseAfter == 250 && g_pauseSec == 3600);
    SetWindowTextW(g_edAfter, L""); SetWindowTextW(g_edSec, L"0"); ReadPauseFields();
    CHECK(g_pauseAfter == 250 && g_pauseSec == 3600);             // leer/0: alter Wert bleibt

    HWND tgt = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"TapLiteFrame", L"", WS_POPUP, -4000, -4000, 50, 50,
                               nullptr, nullptr, g_inst, nullptr);
    ShowWindow(tgt, SW_SHOWNOACTIVATE);
    g_target = tgt; GetWindowRect(tgt, &g_targetRect);
    g_stopEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr); g_stopFlag = 0;
    POINT last = {};
    LONG64 t0 = Qpc(); CHECK(Pause(last, false, 1) == 0);
    LONG64 ms = (Qpc() - t0) * 1000 / g_qpf; CHECK(ms >= 990 && ms < 1300 && g_pauseLeft == 0);
    GetCursorPos(&last); last.x += 100;
    CHECK(Pause(last, true, 5) == 4);                              // Mausbewegung stoppt auch in der Pause
    ShowWindow(tgt, SW_HIDE); CHECK(Pause(last, false, 5) == 1);  // Ziel weg
    SetEvent(g_stopEvt);
    t0 = Qpc(); CHECK(Pause(last, false, 5) == 0 && (Qpc() - t0) < g_qpf / 2);   // F8/F9: sofort
    CloseHandle(g_stopEvt); g_stopEvt = nullptr; DestroyWindow(tgt);

    g_fingers = 2; g_rndNow = 0; SetRange({5, 12});
    if (argc > 1) SaveBmp(argv[1], 360, 552);
    DestroyWindow(g_main);
    printf(fails ? "%d Fehler\n" : "OK\n", fails);
    return fails != 0;
}
