// Hunts for leaks in the renderer by repeating what a long session does, thousands of frames faster.
// memory_test <assets folder> <steady|resize|breed> [seconds]
// memory_test <assets folder> <frames|overlay> <thousands of frames>   counts frames instead of time, with or without the desktop overlay
#include "platform/Overlay.h"
#include "render/Renderer.h"
#include <windows.h>
#include <objbase.h>
#include <psapi.h>
#include <algorithm>
#include <cstdio>
#include <random>
using namespace dog;
static double Private() { PROCESS_MEMORY_COUNTERS_EX m{}; GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m); return double(m.PrivateUsage) / 1e6; }
// Bytes in use inside the 64 MB blocks a graphics driver keeps for itself. If this climbs without end, so will memory.
static double DriverPool(int& blocks) {
    double used = 0; blocks = 0; MEMORY_BASIC_INFORMATION m; std::vector<std::pair<char*, size_t>> part; char* base = nullptr; size_t sum = 0;
    auto close = [&] { if (sum > 60000000 && sum < 72000000) { ++blocks; for (auto [p, n] : part) for (size_t i = 0; i < n; i += 4096) { const auto* q = reinterpret_cast<const unsigned long long*>(p + i); for (int k = 0; k < 512; ++k) if (q[k]) { used += 4096; break; } } } part.clear(); sum = 0; };
    for (char* a = nullptr; VirtualQuery(a, &m, sizeof m); a = static_cast<char*>(m.BaseAddress) + m.RegionSize) { if (m.AllocationBase != base) { close(); base = static_cast<char*>(m.AllocationBase); } if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && m.Protect == PAGE_READWRITE) { part.push_back({static_cast<char*>(m.BaseAddress), m.RegionSize}); sum += m.RegionSize; } } close(); return used;
}
int main(int argc, char** argv) {
    if (argc < 3) return 2; const std::string dir = argv[1], mode = argv[2]; const double secs = argc > 3 ? atof(argv[3]) : 30;
    Gpu gpu; Renderer r; if (FAILED(gpu.Create(GetEnvironmentVariableA("DOG_RTX", nullptr, 0) > 0)) || FAILED(r.Create(gpu))) return 1; const char* files[] = {"golden", "bichon", "corgi"}; DogAsset dog; std::string err;
    auto load = [&](int i) { const std::string p = dir + "/" + files[i] + ".dog"; DogAsset a; if (!a.Load(std::wstring(p.begin(), p.end()), err)) return false; dog = std::move(a); return SUCCEEDED(r.SetDog(dog)); };
    if (!load(0)) { printf("load: %s\n", err.c_str()); return 1; }
    std::mt19937 rng(7); double lows[6], cost = 0, worst = 0; int changes = 0; FrameInput in; in.bottom = -.1f; in.pixelsPerMetre = 640; in.left = -.8f; in.right = .8f; in.top = 1.1f; in.quality = {.5f, 1, 1024, false};
    if (mode == "frames" || mode == "overlay") {   // per-frame leaks: memory after each sixth of a very large number of frames
        Overlay o; CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); if (mode == "overlay" && FAILED(o.Create(gpu, MonitorFromPoint({}, MONITOR_DEFAULTTOPRIMARY), false))) return 1;
        in.left = -.4f; in.right = .4f; in.top = .7f; in.quality = {.1f, 1, 512, false}; std::vector<BoneMatrix> b(dog.rest.size()); for (auto& m : b) m = MakeBone({}, {}, {}); in.bones = b.data(); in.boneCount = int(b.size());
        const int total = int(secs * 1000); const ULONGLONG t0 = GetTickCount64(); double last = 0, pool0 = 0; int blocks = 0; setvbuf(stdout, nullptr, _IONBF, 0);
        for (int n = 1; n <= total; ++n) {
            in.time = float(n) * .016f; if (FAILED(r.Render(in))) return 1; if (mode == "overlay" && FAILED(o.Present(r.image(), r.width(), r.height(), -4000, -4000))) return 1; if (mode == "frames") gpu.context->Flush();
            MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
            if (n == 500) pool0 = DriverPool(blocks); if (n == total) { const double p = DriverPool(blocks); printf("     driver pool: %d block(s), %.1f MB in use, %.2f KB per frame\n", blocks, p / 1e6, (p - pool0) / 1024 / (total - 500)); } if (n % 500 == 0) { const double p = Private(); if (n > 2000 && p - last > 20) printf("     +%.0f MB by frame %d\n", p - last, n); last = p; if (n % 5000 == 0) printf("     frame %d: %.0f MB, %.0f s\n", n, p, double(GetTickCount64() - t0) / 1000); } if (n % (total / 6) == 0) lows[n / (total / 6) - 1] = Private();
        }
        const bool ok = lows[5] < lows[0] + 15 && (DriverPool(blocks) - pool0) / total < 200; printf("  %s  %-7s %d frames in %.0f s: %.0f %.0f %.0f %.0f %.0f %.0f MB\n", ok ? "PASS" : "FAIL", mode.c_str(), total, double(GetTickCount64() - t0) / 1000, lows[0], lows[1], lows[2], lows[3], lows[4], lows[5]); return !ok;
    }
    for (int part = 0; part < 6; ++part) {   // the lowest point of each sixth of the run; a leak lifts it every time
        lows[part] = 1e9; const ULONGLONG end = GetTickCount64() + ULONGLONG(secs * 1000 / 6);
        for (int n = 0; GetTickCount64() < end; ++n) {
            const int before = changes; if (mode == "resize" && n % 6 == 0) { in.left = -.2f * float(1 + rng() % 8); in.right = -in.left; in.top = in.bottom + .4f * float(1 + rng() % 5); ++changes; }
            if (mode == "breed" && n % 12 == 0) { if (!load(++changes % 3)) return 1; }
            std::vector<BoneMatrix> b(dog.rest.size()); for (auto& m : b) m = MakeBone(Quat::Axis({0, 0, 1}, -.4f), {}, {});
            in.bones = b.data(); in.boneCount = int(b.size()); LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0); if (FAILED(r.Render(in))) return 1; QueryPerformanceCounter(&t1); if (changes != before) { const double ms = 1000.0 * double(t1.QuadPart - t0.QuadPart) / double(f.QuadPart); cost += ms; worst = std::max(worst, ms); } Sleep(8); if (n > 6) lows[part] = std::min(lows[part], Private());
        }
    }
    const bool ok = lows[5] < lows[1] * 1.1 + 10; printf("  %s  %-6s %4d changes, low point per sixth: %.0f %.0f %.0f %.0f %.0f %.0f MB, a change costs %.1f ms (worst %.1f)\n", ok ? "PASS" : "FAIL", mode.c_str(), changes, lows[0], lows[1], lows[2], lows[3], lows[4], lows[5], changes ? cost / changes : 0, worst); return !ok;
}
