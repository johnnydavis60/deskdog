// Checks the overlay on every monitor: per-pixel alpha, click-through, focus, cost.
// A checkerboard window is placed behind it and only that area is captured.
#include "platform/Overlay.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace dog;

static void Pump(DWORD ms) {
    const ULONGLONG end = GetTickCount64() + ms;
    do { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(5); }
    while (GetTickCount64() < end);
}
static LRESULT CALLBACK BackProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r);
        HBRUSH a = CreateSolidBrush(RGB(40, 90, 160)), b = CreateSolidBrush(RGB(230, 230, 230));
        for (int y = 0; y < r.bottom; y += 40) for (int x = 0; x < r.right; x += 40) {
            RECT c{x, y, x + 40, y + 40}; FillRect(dc, &c, ((x + y) / 40) % 2 ? a : b); }
        DeleteObject(a); DeleteObject(b); EndPaint(h, &ps); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static std::vector<UINT32> Capture(int x, int y, int n) {
    HDC s = GetDC(nullptr), d = CreateCompatibleDC(s); HBITMAP b = CreateCompatibleBitmap(s, n, n);
    HGDIOBJ old = SelectObject(d, b); BitBlt(d, 0, 0, n, n, s, x, y, SRCCOPY | CAPTUREBLT); SelectObject(d, old);
    BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    std::vector<UINT32> px(size_t(n) * n); GetDIBits(d, b, 0, n, px.data(), &bi, DIB_RGB_COLORS);
    DeleteObject(b); DeleteDC(d); ReleaseDC(nullptr, s); return px;
}
static void SaveBmp(const char* path, const std::vector<UINT32>& px, int n) {
    BITMAPINFOHEADER ih{sizeof(ih), n, -n, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    BITMAPFILEHEADER fh{0x4D42, DWORD(sizeof(fh) + sizeof(ih) + px.size() * 4), 0, 0, sizeof(fh) + sizeof(ih)};
    FILE* f = nullptr; if (fopen_s(&f, path, "wb") || !f) return;
    fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(px.data(), 4, px.size(), f); fclose(f);
}
static int failures = 0;
static void Check(bool ok, const char* what) { printf("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++failures; }
static int Blue(UINT32 p) { return int(p & 255); }
static int Red(UINT32 p) { return int((p >> 16) & 255); }

int main() {
    Gpu gpu; if (FAILED(gpu.Create(false))) { puts("no GPU device"); return 1; }
    printf("Adapter: %ls\n", gpu.adapterName.c_str());
    WNDCLASSW wc{}; wc.lpfnWndProc = BackProc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"DogTestBack"; RegisterClassW(&wc);

    const int N = 400;  // orange disc: opaque centre, half-transparent ring, clear outside
    std::vector<UINT32> img(size_t(N) * N);
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
        float r = std::hypot(x - N / 2.f, y - N / 2.f), a = r < 90 ? 1.f : r < 160 ? .5f : 0.f;
        img[size_t(y) * N + x] = (UINT(a * 255) << 24) | (UINT(a * 240) << 16) | (UINT(a * 140) << 8) | UINT(a * 20); }
    D3D11_TEXTURE2D_DESC td{UINT(N), UINT(N), 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0};
    D3D11_SUBRESOURCE_DATA sd{img.data(), UINT(N * 4), 0}; ComPtr<ID3D11Texture2D> tex; gpu.device->CreateTexture2D(&td, &sd, &tex);

    std::vector<HMONITOR> mons;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM p) { reinterpret_cast<std::vector<HMONITOR>*>(p)->push_back(m); return TRUE; }, LPARAM(&mons));
    int index = 0;
    for (HMONITOR m : mons) {
        const HWND focus = GetForegroundWindow();
        Overlay ov; HRESULT hr = ov.Create(gpu, m, true); RECT b = ov.bounds();
        printf("Monitor %d: origin %ld,%ld size %ldx%ld dpi %u\n", index, b.left, b.top, b.right - b.left, b.bottom - b.top, ov.hwnd() ? GetDpiForWindow(ov.hwnd()) : 0);
        Check(SUCCEEDED(hr), "overlay created"); if (FAILED(hr)) { printf("  hr=0x%08lX\n", hr); ++index; continue; }
        const int ox = 200, oy = 120, sx = b.left + ox, sy = b.top + oy;
        HWND back = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"DogTestBack", L"", WS_POPUP, sx, sy, N, N, nullptr, nullptr, wc.hInstance, nullptr);
        ShowWindow(back, SW_SHOWNOACTIVATE); UpdateWindow(back); ov.SetTopmost(true);
        Check(SUCCEEDED(ov.Present(tex.Get(), N, N, float(ox), float(oy))), "present"); Pump(400);
        auto px = Capture(sx, sy, N); char name[64]; sprintf_s(name, "overlay_%d.bmp", index); SaveBmp(name, px, N);
        const UINT32 c = px[size_t(200) * N + 200], ring = px[size_t(200) * N + 330], out = px[size_t(10) * N + 10];
        printf("  centre %06X ring %06X outside %06X\n", c & 0xFFFFFF, ring & 0xFFFFFF, out & 0xFFFFFF);
        Check(Red(c) > 225 && Blue(c) < 40, "opaque pixels drawn");
        Check(std::abs(Red(ring) - 140) < 14 || std::abs(Red(ring) - 235) < 14, "half-transparent pixels blend with what is behind");
        Check(std::abs(Red(out) - 230) < 6 && std::abs(Blue(out) - 230) < 6, "empty pixels leave the desktop unchanged");
        POINT p{sx + 200, sy + 200};
        Check(WindowFromPoint(p) == back, "clicks pass through by default");
        ov.SetInteractive(true); Check(WindowFromPoint(p) == ov.hwnd(), "takes the mouse when interactive");
        ov.SetInteractive(false); Check(WindowFromPoint(p) == back, "passes through again afterwards");
        Check(GetForegroundWindow() == focus, "focus was not stolen");
        LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
        for (int i = 0; i < 120; ++i) ov.Present(tex.Get(), N, N, ox + 0.f, oy + 0.f);
        QueryPerformanceCounter(&t1); printf("  present: %.3f ms average on the CPU\n", 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart / 120);
        ov.Hide(); Pump(150); px = Capture(sx, sy, N); Check(std::abs(Red(px[size_t(200) * N + 200]) - Blue(px[size_t(200) * N + 200])) < 130 && Red(px[size_t(200) * N + 200]) != 240, "hide removes the image");
        DestroyWindow(back); ++index;
    }
    printf("%d failure(s)\n", failures); return failures;
}
