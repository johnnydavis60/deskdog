#pragma once
#include "brain/Brain.h"
#include <atomic>
#include <memory>
#include <thread>

struct IXAudio2; struct IXAudio2MasteringVoice; struct IXAudio2SourceVoice;
namespace dog {
std::vector<short> Synthesize(Sound s, int variant, float pitch);   // 32 kHz mono
// Small sounds made in code, so the app ships no recordings. The device is closed when nothing plays.
class Audio {
public:
    ~Audio() { Stop(); }
    void Prepare(float pitch);              // builds the sounds in the background
    void Play(Sound s, float volume, float pan);
    void Tick(float dt);                    // releases the audio device after a quiet spell
    void Stop();
    bool ready() const { return ready_; } bool open() const { return engine_ != nullptr; }
private:
    bool Open();
    static constexpr int kVariants = 4, kVoices = 10;
    std::vector<short> clip_[int(Sound::Count)][kVariants];
    std::thread worker_; std::atomic<bool> ready_{false};
    IXAudio2* engine_ = nullptr; IXAudio2MasteringVoice* master_ = nullptr; IXAudio2SourceVoice* voice_[kVoices] = {}; int next_ = 0, last_[int(Sound::Count)] = {}; float quiet_ = 0; unsigned channels_ = 2, seed_ = 9;
};
}
