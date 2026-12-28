#include "audio/Audio.h"
#include <windows.h>
#include <xaudio2.h>

namespace dog {
namespace {
constexpr float kRate = 32000;
struct Noise { unsigned s; float operator()() { s = s * 1664525u + 1013904223u; return float(int(s)) / 2147483648.f; } };
struct Band {   // resonant band-pass filter
    float a1 = 0, a2 = 0, b0 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void Set(float hz, float q) { const float w = 2 * kPi * std::min(hz, 15000.f) / kRate, al = std::sin(w) / (2 * q), a0 = 1 + al; b0 = al / a0; a1 = -2 * std::cos(w) / a0; a2 = (1 - al) / a0; }
    float operator()(float x) { const float y = b0 * (x - x2) - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
};
float Env(float t, float attack, float length) { return t < 0 || t > length ? 0 : std::min(t / attack, 1.f) * std::pow(1 - t / length, 1.6f); }
}

std::vector<short> Synthesize(Sound id, int variant, float pitch) {
    Noise n{unsigned(id) * 7919u + unsigned(variant) * 104729u + 17u}; const float v = 1 + (float(variant) - 1.5f) * .07f, p = pitch * v; float len = .3f;
    switch (id) { case Sound::Step: len = .05f; break; case Sound::Bark: len = .26f; break; case Sound::Whine: len = .75f; break; case Sound::Pant: len = 1.35f; break; case Sound::Sniff: len = .36f; break; case Sound::Crunch: len = .20f; break; case Sound::Lap: len = .11f; break; case Sound::Squeak: len = .34f; break; case Sound::Jingle: len = .45f; break; case Sound::Snore: len = 2.6f; break; case Sound::Yawn: len = 1.5f; break; case Sound::Shake: len = 1.0f; break; case Sound::Bounce: len = .11f; break; case Sound::Scratch: len = .13f; break; case Sound::Sigh: len = 1.2f; break; case Sound::Growl: len = 1.15f; break; case Sound::Snow: len = .26f; break; case Sound::Splash: len = .85f; break; default: break; }
    std::vector<float> o(size_t(len * kRate)); Band f1, f2, f3, f4; float ph = 0, ph2 = 0, wander = 0, grit = 0;
    for (size_t i = 0; i < o.size(); ++i) {
        const float t = float(i) / kRate, w = n(); wander += (w - wander) * .002f; float s = 0;
        switch (id) {
        case Sound::Step: if (!i) { f1.Set(230 * v, 1.2f); f2.Set(2600 * v, 1.5f); } s = f1(w) * Env(t, .002f, .05f) * 2.4f + f2(w) * Env(t, .001f, .012f) * .5f; break;
        case Sound::Bark: {   // buzzy voice source through throat resonances, with breath on top
            const float u = t / len, hz = p * (330 + 260 * std::sin(std::min(u * 2.1f, 1.f) * kPi * .72f) - 170 * u) * (1 + wander * .8f); ph += hz / kRate; const float saw = 2 * (ph - std::floor(ph)) - 1; grit += ((saw > 0 ? 1.f : -1.f) * .3f + saw - grit) * .5f; const float open = std::sin(std::min(u * 1.25f, 1.f) * kPi);
            if (i % 32 == 0) { f1.Set(p * (520 + 420 * open), 3.2f); f2.Set(p * (1150 + 520 * open), 4.5f); f3.Set(p * 2700, 4); } const float src = grit + w * .38f; s = (f1(src) * 2.2f + f2(src) * 1.5f + f3(src) * .7f) * Env(t, .008f, len) * 1.6f; s = std::tanh(s * 1.7f) * .75f; break; }
        case Sound::Whine: { const float u = t / len, hz = p * (880 + 260 * std::sin(u * kPi) + 14 * std::sin(t * 38)); ph += hz / kRate; s = (std::sin(ph * 2 * kPi) + .22f * std::sin(ph * 4 * kPi) + .10f * std::sin(ph * 6 * kPi)) * std::sin(u * kPi) * .5f + w * .008f; break; }
        case Sound::Pant: { const float c = std::fmod(t * 2.9f, 1.f), in = c < .45f ? std::sin(c / .45f * kPi) : 0, out = c > .5f ? std::sin((c - .5f) / .5f * kPi) : 0; if (!i) { f1.Set(1500 * p, 1.1f); f2.Set(850 * p, 1.2f); } s = (f1(w) * in * .7f + f2(w) * out * 1.15f) * std::min(1.f, (len - t) * 5); break; }
        case Sound::Sniff: { const float c = std::fmod(t, .18f); if (!i) { f1.Set(2400 * p, 1.6f); f2.Set(4300 * p, 1.8f); } s = (f1(w) + f2(w) * .6f) * Env(c, .035f, .12f) * 1.3f; break; }
        case Sound::Crunch: { if (!i) { f1.Set(1300 * v, 1.4f); f2.Set(3300 * v, 2); } const float crack = std::fabs(n()) > .985f ? 1.f : 0.f; ph += (crack - ph) * (crack > 0 ? 1.f : .02f); s = (f1(w) + f2(w) * .8f) * ph * Env(t, .004f, len) * 3.2f + f1(w * .15f) * Env(t, .01f, len); break; }
        case Sound::Lap: { const float hz = 420 + 900 * t / len; ph += hz * v / kRate; if (!i) f1.Set(1800 * v, 1.3f); s = std::sin(ph * 2 * kPi) * Env(t - .02f, .006f, .05f) * .55f + f1(w) * Env(t, .006f, .08f) * .9f; break; }
        case Sound::Squeak: { const float u = t / len, hz = 1450 * v * (1 + .42f * std::sin(u * kPi)) * (1 + .03f * std::sin(t * 190)); ph += hz / kRate; s = std::tanh(2 * std::sin(ph * 2 * kPi) + .8f * std::sin(ph * 6 * kPi)) * std::sin(std::pow(u, .6f) * kPi) * .42f; break; }
        case Sound::Jingle: for (int k = 0; k < 5; ++k) { const float at = k * .055f + .01f * float(variant), d = t - at; if (d > 0) s += std::sin(d * 2 * kPi * (3900 + 830 * float(k * (variant + 2) % 5))) * std::exp(-d * 26) * .17f; } break;
        case Sound::Snore: { const float u = t / len, in = u < .45f ? std::sin(u / .45f * kPi) : 0, out = u > .55f ? std::sin((u - .55f) / .45f * kPi) : 0; ph += (34 * p + 40 * wander) / kRate; const float flap = std::pow(.5f + .5f * std::sin(ph * 2 * kPi), 3.f); if (!i) { f1.Set(330 * p, 1.6f); f2.Set(720 * p, 1.4f); } s = f1(w) * in * (.25f + 1.8f * flap) * 1.5f + f2(w) * out * .45f; break; }
        case Sound::Yawn: { const float u = t / len, hz = p * (620 * std::exp(-u * 1.1f) + 130 * std::sin(u * kPi)); ph += hz / kRate; if (i % 32 == 0) f1.Set(p * (900 + 700 * std::sin(u * kPi)), 1.6f); s = f1(w) * std::sin(u * kPi) * .8f + (std::sin(ph * 2 * kPi) + .3f * std::sin(ph * 4 * kPi)) * Env(u - .30f, .15f, .55f) * .30f; break; }
        case Sound::Shake: { ph += 10 * v / kRate; const float flap = std::pow(std::fabs(std::sin(ph * kPi)), 5.f); if (!i) { f1.Set(700 * v, .9f); f2.Set(2100 * v, 1); } s = (f1(w) * 1.6f + f2(w) * .6f) * flap * std::sin(t / len * kPi) * 1.5f; break; }
        case Sound::Bounce: { ph += (260 * v * std::exp(-t * 9) + 70) / kRate; if (!i) f1.Set(900 * v, 1); s = std::sin(ph * 2 * kPi) * Env(t, .001f, len) * .9f + f1(w) * Env(t, .001f, .02f); break; }
        case Sound::Scratch: { if (!i) { f1.Set(2200 * v, .9f); f2.Set(4800 * v, 1.2f); } ph2 += 90 / kRate; s = (f1(w) + f2(w) * .6f) * std::sin(t / len * kPi) * (.6f + .4f * std::sin(ph2 * 2 * kPi)); break; }
        case Sound::Sigh: { const float u = t / len; if (i % 32 == 0) f1.Set(p * (1300 - 700 * u), 1.1f); s = f1(w) * std::pow(std::sin(std::pow(u, .5f) * kPi), 1.5f) * 1.1f; break; }
        case Sound::Splash: {   // the skin snaps, water slaps, then drops patter down
            if (!i) { f1.Set(520 * v, .7f); f2.Set(2900 * v, 1.0f); } const float hit = std::fabs(n()) > .9990f ? 1.f : 0.f; ph += (hit - ph) * (hit > 0 ? 1.f : .006f);
            s = w * Env(t, .0008f, .016f) * 1.1f + f1(w) * Env(t - .006f, .008f, .30f) * 1.7f + f2(w) * (Env(t - .010f, .014f, .42f) * .8f + ph * Env(t - .12f, .05f, len - .12f) * 1.5f); break; }
        case Sound::Snow: { if (!i) { f1.Set(620 * v, .8f); f2.Set(2500 * v, 1.1f); } const float grain = std::fabs(n()) > .96f ? 1.f : 0.f; ph += (grain - ph) * (grain > 0 ? 1.f : .012f); s = f1(w) * Env(t, .002f, .16f) * 1.5f + f2(w) * (.25f + ph) * Env(t, .003f, len) * .8f; break; }   // a soft crunching thud
        case Sound::Growl: {   // playful: a low, rattling voice that rises a little, never a snarl
            const float u = t / len, hz = p * (96 + 22 * std::sin(u * kPi) + 30 * u) * (1 + wander * 1.6f); ph += hz / kRate; ph2 += (25 + 5 * std::sin(t * 7)) * v / kRate; const float saw = 2 * (ph - std::floor(ph)) - 1, rattle = .45f + .55f * std::pow(.5f + .5f * std::sin(ph2 * 2 * kPi), 1.5f); if (i % 32 == 0) { f1.Set(p * (330 + 120 * std::sin(u * kPi)), 2.4f); f2.Set(p * 860, 3); f3.Set(p * 1900, 2.5f); }
            const float src = saw * rattle + w * .20f * rattle; s = std::tanh((f1(src) * 2.0f + f2(src) * 1.1f + f3(src) * .35f) * 1.4f) * std::pow(std::sin(std::pow(u, .7f) * kPi), .8f); break; }
        default: break;
        }
        o[i] = s;
    }
    float peak = .001f; for (float x : o) peak = std::max(peak, std::fabs(x)); std::vector<short> out(o.size()); const size_t fade = 160;
    for (size_t i = 0; i < o.size(); ++i) { const float e = std::min({1.f, float(i) / 24, float(o.size() - i) / fade}); out[i] = short(o[i] / peak * .85f * e * 32767); } return out;
}

void Audio::Prepare(float pitch) {
    if (worker_.joinable()) worker_.join(); for (auto*& x : voice_) if (x) { x->DestroyVoice(); x = nullptr; } ready_ = false;
    worker_ = std::thread([this, pitch] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); for (int s = 0; s < int(Sound::Count); ++s) for (int k = 0; k < kVariants; ++k) clip_[s][k] = Synthesize(Sound(s), k, pitch); ready_ = true; });
}
bool Audio::Open() {
    if (engine_) return true; if (FAILED(XAudio2Create(&engine_, 0, XAUDIO2_DEFAULT_PROCESSOR))) return false;
    if (FAILED(engine_->CreateMasteringVoice(&master_, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, nullptr, nullptr, AudioCategory_SoundEffects))) { engine_->Release(); engine_ = nullptr; master_ = nullptr; return false; }
    XAUDIO2_VOICE_DETAILS d; master_->GetVoiceDetails(&d); channels_ = d.InputChannels; return true;
}
void Audio::Play(Sound s, float volume, float pan) {
    if (!ready_ || volume < .004f || !Open()) return; const int id = int(s); seed_ = seed_ * 1664525u + 1013904223u; int k = int(seed_ >> 20) % kVariants; if (k == last_[id]) k = (k + 1) % kVariants; last_[id] = k; const auto& c = clip_[id][k]; quiet_ = 0;
    auto*& v = voice_[next_]; next_ = (next_ + 1) % kVoices; const WAVEFORMATEX f{WAVE_FORMAT_PCM, 1, DWORD(kRate), DWORD(kRate) * 2, 2, 16, 0}; if (!v && FAILED(engine_->CreateSourceVoice(&v, &f, 0, 1.3f))) { v = nullptr; return; }
    v->Stop(); v->FlushSourceBuffers(); XAUDIO2_BUFFER b{}; b.Flags = XAUDIO2_END_OF_STREAM; b.AudioBytes = UINT32(c.size() * 2); b.pAudioData = reinterpret_cast<const BYTE*>(c.data()); v->SetFrequencyRatio(.95f + .1f * float(seed_ >> 8 & 255) / 255); v->SetVolume(volume);
    if (channels_ >= 2) { float m[16] = {}; const float a = (std::clamp(pan, -1.f, 1.f) * .7f + 1) * kPi / 4; m[0] = std::cos(a); m[1] = std::sin(a); v->SetOutputMatrix(nullptr, 1, std::min(channels_, 16u), m); } v->SubmitSourceBuffer(&b); v->Start();
}
void Audio::Tick(float dt) { if (!engine_) return; quiet_ += dt; if (quiet_ > 12) { for (auto*& v : voice_) if (v) { v->DestroyVoice(); v = nullptr; } master_->DestroyVoice(); master_ = nullptr; engine_->Release(); engine_ = nullptr; } }
void Audio::Stop() { quiet_ = 100; Tick(0); if (worker_.joinable()) worker_.join(); }
}
