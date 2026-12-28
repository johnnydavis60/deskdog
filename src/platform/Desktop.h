#pragma once
#include <windows.h>
#include <vector>

namespace dog {
struct DesktopWindow { HWND hwnd; RECT rect; };
struct Screen { HMONITOR handle; RECT bounds, work; UINT dpi; };
std::vector<Screen> Screens();
// Ordinary visible windows on a monitor, front to back, using their true visible edges.
std::vector<DesktopWindow> VisibleWindows(HMONITOR monitor);
bool WindowRect(HWND h, RECT& r);
bool FullscreenAppOn(const Screen& s);     // a game, film or presentation has the whole screen
}
