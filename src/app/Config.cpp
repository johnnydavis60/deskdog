#include "app/Config.h"
#include <shlobj.h>
#include <fstream>
#include <map>
#include <sstream>

namespace dog {
namespace {
std::string Utf8(const std::wstring& w) { std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr)), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr); return s; }
std::wstring Wide(const std::string& s) { std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size())); return w; }
// One list of fields serves both reading and writing.
template <class C, class F> void Fields(C& c, F&& f) {
    f("breed", c.breed, 0, 2); f("profile", c.profile, 0, 3); f("treat", c.treat, 0, 3); f("toy", c.toy, 0, 6); f("food", c.food, 0, 2); f("snow", c.snow, 0, 4); f("balloon", c.balloon, 0, 3); f("size", c.size, .5f, 2.f); f("activity", c.activity, .2f, 2.f); f("frequency", c.frequency, .4f, 2.f); f("portion", c.portion, .2f, 1.f);
    f("sound", c.sound, false, true); f("quiet_mode", c.quietMode, false, true); f("random", c.random, false, true); f("topmost", c.topmost, false, true); f("roam", c.roam, false, true); f("cursor", c.cursor, false, true); f("windows", c.windows, false, true); f("hide_fullscreen", c.hideFullscreen, false, true); f("quiet_hours", c.quietHours, false, true); f("startup", c.startup, false, true);
    f("master", c.master, 0.f, 1.f); f("ambient", c.ambient, 0.f, 1.f); f("interaction", c.interaction, 0.f, 1.f); f("quiet_from", c.quietFrom, 0, 23); f("quiet_to", c.quietTo, 0, 23); f("monitor", c.monitor, 0, 15);
    for (int i = 0; i < HkCount; ++i) { const std::string n = "key" + std::to_string(i); f(n + "_mods", c.keys[i].mods, 0u, 15u); f(n, c.keys[i].key, 0u, 255u); }
    for (int i = 0; i < 3; ++i) { const std::string n = "dog" + std::to_string(i) + "_"; auto& d = c.needs[i]; f(n + "coat", c.coat[i], 0, 2); f(n + "bond", c.bond[i], 0.f, 1.f); f(n + "happiness", d.happiness, 0.f, 1.f); f(n + "energy", d.energy, 0.f, 1.f); f(n + "hunger", d.hunger, 0.f, 1.f); f(n + "thirst", d.thirst, 0.f, 1.f); f(n + "affection", d.affection, 0.f, 1.f); f(n + "playfulness", d.playfulness, 0.f, 1.f); f(n + "sleepiness", d.sleepiness, 0.f, 1.f); f(n + "attention", d.attention, 0.f, 1.f); }
}
}
std::wstring Config::Folder() {
    wchar_t t[MAX_PATH]; if (const DWORD n = GetEnvironmentVariableW(L"DOG_DATA", t, MAX_PATH); n && n < MAX_PATH) return t;
    PWSTR p = nullptr; std::wstring f = L"."; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) f = std::wstring(p) + L"\\DesktopDog"; CoTaskMemFree(p); CreateDirectoryW(f.c_str(), nullptr); return f;
}
bool Config::Load(const std::wstring& path) {
    std::ifstream in(path); if (!in) return false; std::map<std::string, std::string> kv; std::string l; while (std::getline(in, l)) if (const size_t e = l.find('='); e != std::string::npos) kv[l.substr(0, e)] = l.substr(e + 1);
    Fields(*this, [&](const std::string& k, auto& v, auto lo, auto hi) { if (auto it = kv.find(k); it != kv.end()) { std::istringstream s(it->second); std::remove_reference_t<decltype(v)> x{}; if (s >> x) { if constexpr (std::is_floating_point_v<decltype(x)>) if (!std::isfinite(x)) return; v = std::clamp(x, decltype(x)(lo), decltype(x)(hi)); } } });
    for (int i = 0; i < 3; ++i) if (auto it = kv.find("dog" + std::to_string(i) + "_name"); it != kv.end() && !it->second.empty()) name[i] = Wide(it->second).substr(0, 24); return true;
}
bool Config::Save(const std::wstring& path) const {   // write beside, then swap, so a crash cannot lose the dog
    const std::wstring tmp = path + L".tmp"; { std::ofstream out(tmp, std::ios::trunc); if (!out) return false; Fields(*this, [&](const std::string& k, const auto& v, auto, auto) { out << k << '=' << v << '\n'; }); for (int i = 0; i < 3; ++i) out << "dog" << i << "_name=" << Utf8(name[i]) << '\n'; if (!out.flush()) return false; } return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}
}
