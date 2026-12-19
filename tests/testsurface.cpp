// Lokale Testoberflaeche: zaehlt Klicks und zeigt Statistik im Fenstertitel.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
static long n, minx = 99999, miny = 99999, maxx = -1, maxy = -1;
static LRESULT CALLBACK P(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_LBUTTONDOWN: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        ++n; if (x < minx) minx = x; if (x > maxx) maxx = x; if (y < miny) miny = y; if (y > maxy) maxy = y;
        wchar_t b[128]; wsprintfW(b, L"TESTFLAECHE n=%ld x=%ld..%ld y=%ld..%ld", n, minx, maxx, miny, maxy);
        SetWindowTextW(w, b);
        return 0;
    }
    case WM_PAINT: { PAINTSTRUCT ps; HDC d = BeginPaint(w, &ps); FillRect(d, &ps.rcPaint, (HBRUSH)GetStockObject(GRAY_BRUSH)); EndPaint(w, &ps); return 0; }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
int WINAPI wWinMain(HINSTANCE i, HINSTANCE, LPWSTR, int) {
    WNDCLASSW c = {}; c.lpfnWndProc = P; c.hInstance = i; c.lpszClassName = L"TS"; c.hCursor = LoadCursor(0, IDC_ARROW); RegisterClassW(&c);
    HWND w = CreateWindowW(L"TS", L"TESTFLAECHE n=0", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 800, 600, 0, 0, i, 0);
    MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } (void)w; return 0;
}
