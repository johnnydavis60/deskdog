// Writes every synthesized sound to a WAV file and checks its level, length and edges. sound_test <folder>
#include "audio/Audio.h"
#include <windows.h>
#include <objbase.h>
#include <cstdio>
using namespace dog;
int main(int argc, char** argv) {
    static const char* names[] = {"step", "bark", "whine", "pant", "sniff", "crunch", "lap", "squeak", "jingle", "snore", "yawn", "shake", "bounce", "scratch", "sigh", "growl", "snow", "splash"}; static_assert(sizeof names / sizeof *names == size_t(Sound::Count)); int bad = 0;
    for (int s = 0; s < int(Sound::Count); ++s) for (int k = 0; k < 4; ++k) {
        const auto c = Synthesize(Sound(s), k, 1); double sum = 0; int peak = 0, flat = 0, cross = 0; for (size_t i = 0; i < c.size(); ++i) { sum += double(c[i]) * c[i]; peak = std::max(peak, std::abs(int(c[i]))); flat += std::abs(int(c[i])) >= 32700; cross += i && (c[i] < 0) != (c[i - 1] < 0); }
        const double rms = c.empty() ? 0 : std::sqrt(sum / double(c.size())); const bool ok = !c.empty() && peak > 8000 && !flat && rms > 300 && std::abs(int(c.front())) < 500 && std::abs(int(c.back())) < 500; bad += !ok;
        if (k == 0 || !ok) printf("  %s  %-8s %.2f s  peak %5d  rms %5.0f  about %5.0f Hz\n", ok ? "PASS" : "FAIL", names[s], double(c.size()) / 32000, peak, rms, cross * 16000.0 / double(c.size()));
        if (argc > 1 && k == 0) { FILE* f = nullptr; if (!fopen_s(&f, (std::string(argv[1]) + "/" + names[s] + ".wav").c_str(), "wb") && f) { const unsigned n = unsigned(c.size() * 2), h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 0x00010001, 32000, 64000, 0x00100002, 0x61746164, n}; fwrite(h, 4, 11, f); fwrite(c.data(), 2, c.size(), f); fclose(f); } }
    }
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); Audio a; a.Prepare(1); for (int i = 0; i < 300 && !a.ready(); ++i) ::Sleep(20); a.Play(Sound::Step, .005f, 0);   // barely audible
    const bool opened = a.open(); printf("  %s  opens the sound device and plays\n", opened ? "PASS" : "FAIL"); bad += !opened; for (int i = 0; i < 14; ++i) a.Tick(1); const bool freed = !a.open(); printf("  %s  lets the device go when quiet\n", freed ? "PASS" : "FAIL"); bad += !freed;
    printf("%d failure(s)\n", bad); return bad;
}
