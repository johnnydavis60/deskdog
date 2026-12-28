#pragma once
#include <windows.h>
#include "brain/Brain.h"

namespace dog {
enum Hotkey { HkTreat, HkFood, HkWater, HkThrow, HkCall, HkHide, HkSettings, HkSnow, HkBalloon, HkCount };
struct KeyCombo { UINT mods = 0, key = 0; };

struct Config {
    int breed = 0, coat[3] = {}, profile = 1, treat = 0, toy = 0, food = 0, snow = 4, balloon = 3;   // snow: small, medium, large, giant, mixed; balloon: small, medium, large, mixed
    std::wstring name[3] = {L"Sunny", L"Coco", L"Biscuit"};
    float size = 1, activity = 1, frequency = 1, portion = .6f;
    bool sound = true, quietMode = false, random = true, topmost = true, roam = true, cursor = true, windows = true, hideFullscreen = true, quietHours = true, startup = false;
    float master = .5f, ambient = .6f, interaction = .8f; int quietFrom = 22, quietTo = 7, monitor = 0;
    KeyCombo keys[HkCount] = {{MOD_CONTROL | MOD_ALT, 'T'}, {MOD_CONTROL | MOD_ALT, 'F'}, {MOD_CONTROL | MOD_ALT, 'W'}, {MOD_CONTROL | MOD_ALT, 'B'}, {MOD_CONTROL | MOD_ALT, 'C'}, {MOD_CONTROL | MOD_ALT, 'H'}, {MOD_CONTROL | MOD_ALT, 'S'}, {MOD_CONTROL | MOD_ALT, 'N'}, {MOD_CONTROL | MOD_ALT, 'P'}};
    Needs needs[3]; float bond[3] = {};

    static std::wstring Folder();              // %LOCALAPPDATA%\DesktopDog, or DOG_DATA for tests
    bool Load(const std::wstring& path); bool Save(const std::wstring& path) const;
    static std::wstring Default() { return Folder() + L"\\dog.ini"; }
};
}
