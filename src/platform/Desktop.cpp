#include "platform/Desktop.h"
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <cwchar>

namespace dog {
std::vector<Screen> Screens() {
    std::vector<Screen> out; EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM p) { MONITORINFO mi{sizeof(mi)}; if (GetMonitorInfoW(m, &mi)) { UINT x = 96, y = 96; GetDpiForMonitor(m, MDT_EFFECTIVE_DPI, &x, &y); auto& v = *reinterpret_cast<std::vector<Screen>*>(p); const Screen s{m, mi.rcMonitor, mi.rcWork, x}; if (mi.dwFlags & MONITORINFOF_PRIMARY) v.insert(v.begin(), s); else v.push_back(s); } return TRUE; }, LPARAM(&out)); return out;
}
bool WindowRect(HWND h, RECT& r) { return IsWindow(h) && IsWindowVisible(h) && !IsIconic(h) && SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)); }
static bool Shell(HWND h) { wchar_t c[64]{}; GetClassNameW(h, c, 64); for (auto* n : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"DesktopDogOverlay"}) if (!wcscmp(c, n)) return true; return false; }
std::vector<DesktopWindow> VisibleWindows(HMONITOR m) {
    struct Ctx { HMONITOR m; std::vector<DesktopWindow> v; } c{m, {}};
    EnumWindows([](HWND h, LPARAM p) { auto& x = *reinterpret_cast<Ctx*>(p); RECT r; int cloak = 0; if (!IsWindowVisible(h) || IsIconic(h) || (GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT)) || Shell(h)) return TRUE; if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloak, sizeof cloak)) && cloak) return TRUE; if (!WindowRect(h, r) || r.right - r.left < 200 || r.bottom - r.top < 120 || MonitorFromRect(&r, MONITOR_DEFAULTTONULL) != x.m) return TRUE; x.v.push_back({h, r}); return x.v.size() < 24 ? TRUE : FALSE; }, LPARAM(&c)); return c.v;
}
bool FullscreenAppOn(const Screen& s) { const HWND f = GetForegroundWindow(); RECT r; if (!f || Shell(f) || !GetWindowRect(f, &r)) return false; const LONG_PTR st = GetWindowLongPtrW(f, GWL_STYLE); return r.left <= s.bounds.left && r.top <= s.bounds.top && r.right >= s.bounds.right && r.bottom >= s.bounds.bottom && (st & WS_CAPTION) != WS_CAPTION && MonitorFromWindow(f, MONITOR_DEFAULTTONULL) == s.handle; }
}
