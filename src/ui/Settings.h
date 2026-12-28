#pragma once
#include "app/Breeds.h"
#include "app/Config.h"
#include <functional>
#include <memory>

namespace dog {
struct SettingsHost {
    Config* config = nullptr;
    std::function<void()> changed;                          // a value was edited; apply it
    std::function<const Needs&()> needs; std::function<float()> bond;
    std::function<void()> resetPersonality, saveProfile, loadProfile;
    std::function<bool(int)> hotkeyFree;                    // false when another app owns the shortcut
};
// Drawn with Direct2D. Exists only while open, so it costs nothing in the background.
void OpenSettings(HINSTANCE inst, SettingsHost host);
void CloseSettings();
bool SettingsOpen();
bool SettingsMessage(MSG& m);                               // true when the settings window used the message
bool SaveSettingsImage(const wchar_t* path, int tab);       // for tests: draws a page to a PNG file
}
